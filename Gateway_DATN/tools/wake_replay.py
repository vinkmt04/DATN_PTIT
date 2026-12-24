"""Replay the gateway wake detector offline. Run from the repo with Python 3.11,
numpy, scipy and webrtcvad-wheels. Requires Linux g++/make (or WSL on Windows).
Generated audio, model objects and executables live only in temporary directories.
"""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile
import wave

import numpy as np
from scipy.ndimage import binary_closing
from scipy.signal import lfilter, resample_poly
import webrtcvad

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'dataset_tools'
EI = ROOT / 'components/edge_impulse'
RATE = 16000
SLICE = 4000


def read(p):
    with wave.open(str(p)) as w:
        if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (RATE, 1, 2):
            raise ValueError(f'Expected mono PCM16 at 16 kHz: {p}')
        return np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(float)


def dc(x):
    return lfilter([.96722728, -1.93445457, .96722728], [1, -1.93338092, .93552890], x)


def phrases(x):
    # Estimate boundaries from energy only. Never select by classifier score.
    frames = dc(x[:len(x)//320*320]).reshape(-1, 320)
    rms = np.sqrt(np.mean(frames**2, axis=1))
    mask = binary_closing(rms > max(250, 2.5*np.percentile(rms, 20)), np.ones(9))
    edges = np.diff(mask.astype(int), prepend=0, append=0)
    for a, b in zip(np.flatnonzero(edges == 1), np.flatnonzero(edges == -1)):
        if 15 <= b-a <= 80:
            yield x[(a-3)*320:(b+3)*320], (b-a+3)*320


def cases():
    rng = np.random.default_rng(2026)
    noise = sorted((DATA/'dataset/noise').glob('*.wav'))
    bg = dc(read(noise[0]))
    seen = set()
    paths = list((DATA/'converted_wav').glob('*.wav')) + list((DATA/'dataset/hey_cherry').glob('*.wav'))
    for p in sorted(paths):
        name = p.stem.lower()
        if name.startswith(('bat_', 'tat_')):
            continue
        x = read(p)
        key = hashlib.sha256(x.tobytes()).digest()
        if key in seen:
            continue
        seen.add(key)
        positive = name.startswith('hey_cherry')
        label = 'wake' if positive else 'similar'
        for clip, end in phrases(x):
            def trial(kind, signal, stop, shift=0, mix=False):
                lead = RATE + shift
                y = np.pad(signal, (lead, RATE))
                if mix:
                    j = rng.integers(0, len(bg)-len(y))
                    n = bg[j:j+len(y)]
                    y += n * (np.std(signal) / (max(np.std(n), 1)*10**(12/20)))
                return kind, y, lead+stop
            yield trial(label, clip, end)
            for shift in (1000, 2000, 3000):
                yield trial(label+'_shift', clip, end, shift)
            if positive:
                yield trial('low', clip*.35, end)
                yield trial('noise12dB', clip, end, mix=True)
                for k in (9, 11):
                    yield trial('fast' if k == 9 else 'slow', resample_poly(clip,k,10), end*k//10)
                cut = 960 + int(.65*(end-960))
                prefix = clip[:cut].copy()
                prefix[-160:] *= np.linspace(1,0,160)
                yield trial('prefix', prefix, cut)
    for p in sorted((DATA/'wakeword_test_samples').glob('hoicham_0*.wav')):
        for shift in (0,1000,2000,3000):
            yield 'hoicham', np.pad(read(p),(RATE+shift,RATE)), 0
    # Separate stress check near the recorded gateway RMS range. Use
    # another noise recording and avoid overloading the virtual microphone.
    room = dc(read(noise[-1]))
    for p in sorted((DATA/'converted_wav').glob('*.wav')):
        if p.stem.lower().startswith(('bat_', 'tat_')):
            continue
        for clip, end in phrases(read(p)):
            y = np.pad(clip * (240/max(np.std(clip),1)), (RATE,RATE))
            j = rng.integers(0, len(room)-len(y))
            n = room[j:j+len(y)]
            key = 'room_wake' if p.stem.lower().startswith('hey_cherry') else 'room_similar'
            yield key, y+n*(60/max(1,np.std(n))), RATE+end
    for p in noise + sorted((DATA/'dataset/unknown').glob('*.wav')):
        yield p.parent.name, read(p), 0


LABELS = ('hey_cherry', 'noise', 'similar', 'unknown')


def export_cases(root):
    """Use the export's manual cuts. Keep test and training metrics separate."""
    files = json.loads((root/'info.labels').read_text(encoding='utf8'))['files']
    seen = {}
    room = dc(read(DATA/'dataset/noise/noise.9.wav'))
    rng = np.random.default_rng(2026)
    for item in sorted(files, key=lambda f: f['path']):
        split, label = item['category'], item['label']['label']
        path = (root/item['path']).resolve()
        if split not in ('training', 'testing') or label not in LABELS or not path.is_relative_to(root.resolve()):
            raise ValueError(item['path'])
        if split == 'testing' and path.name.lower().startswith('hey_cherry.hoicham_'):
            label = 'hoicham'  # Known negative recordings, leave the export untouched.
        x = read(path)
        digest = hashlib.sha256(x.tobytes()).digest()
        if digest in seen and seen[digest] != split:
            raise ValueError(f'Identical PCM in both splits: {path.name}')
        seen[digest] = split
        key = split+'/'+label
        # Direct model comparison is limited to one-second labelled clips.
        if len(x) in (RATE, RATE+1):
            yield 'direct/'+key, x[:RATE], 0
        if label in ('unknown', 'noise'):
            yield key, np.pad(x, (RATE, RATE)), 0
            continue
        # Approximate speech end for latency only, without trimming the clip.
        rms = np.sqrt(np.mean(dc(x[:len(x)//320*320]).reshape(-1,320)**2, axis=1))
        active = np.flatnonzero(rms > max(2.5*np.percentile(rms, 10), .1*rms.max()))
        end = (active[-1]+1)*320 if len(active) else 0
        for shift in range(0, SLICE, 1000):
            lead = RATE+shift
            yield key, np.pad(x,(lead,RATE)), lead+end if end else 0
        y = np.pad(x * (240/max(np.std(x),1)), (RATE,RATE))
        start = rng.integers(0,len(room)-len(y))
        n = room[start:start+len(y)]
        yield key+'_room', y+n*(60/max(1,np.std(n))), RATE+end if end else 0


def encode(path, trials, vad_settings):
    rows = []
    with path.open('wb') as f:
        for kind, x, end in trials:
            if kind.startswith('direct/'):
                rows.append((kind,0,0))
                f.write(struct.pack('<i',-1))
                f.write(x.astype('<i2').tobytes())
                continue
            y = dc(np.clip(x,-32768,32767))
            pcm = np.clip(np.pad(y,(0,-len(y)%SLICE)), -32768,32767).astype('<i2').reshape(-1,SLICE)
            # Separate WebRTC state for legacy and wake-assisted firmware.
            detectors = (webrtcvad.Vad(3), webrtcvad.Vad(3))
            quiet = 0
            assist = [0, 0]
            rows.append((kind,end,len(pcm)))
            f.write(struct.pack('<i',len(pcm)))
            for chunk in pcm:
                mask = 0
                for j, sub in enumerate(chunk.reshape(4,1000)):
                    samples = sub.astype(np.int32)
                    rms = int(np.sqrt(np.mean(samples ** 2)))
                    # Replay uses a fixed floor of 15. Keep each revision's
                    # arming delay and one-second assist window independent.
                    quiet = quiet + 1 if rms <= 24 else 0
                    for lane, vad in enumerate(detectors):
                        delay, max_gain = vad_settings[lane]
                        if delay and quiet >= delay:
                            assist[lane] = 17
                        elif assist[lane]:
                            assist[lane] -= 1
                        gain = max(3, min(max_gain, 600 // rms)) if assist[lane] and rms >= 36 else 3
                        frames = np.clip(samples[:960] * gain,
                                         -32767,32767).astype('<i2').reshape(2,480)
                        flags = [vad.is_speech(a.tobytes(), RATE) for a in frames]
                        mask |= int(any(flags)) << (j + 4 * lane)
                f.write(bytes((mask,15)))
                f.write(chunk.tobytes())
    return rows


def report(rows, tables):
    kinds, ends, sizes = map(np.asarray, zip(*rows))
    for table in tables.values():
        if table.shape != (len(rows),4) or np.any(table[:,2] > sizes):
            raise ValueError('Invalid replay output')
    print('Direct top-1 counts in order', LABELS)
    print('Stream: trials | hits (events), early, median delay ms, NN/s, misses with peak >=90%')
    for kind in dict.fromkeys(kinds):
        idx = kinds == kind
        if kind.startswith('direct/'):
            labels = tables['current'][idx,0].astype(int)
            print(kind, len(labels), np.bincount(labels, minlength=len(LABELS)))
            continue
        print(f'{kind:13s} {idx.sum():4d}', end='')
        for key, table in tables.items():
            hits, first, calls, peak = table[idx].T
            delay = (first*SLICE - ends[idx])/16
            valid = (first > 0) & (ends[idx] > 0)
            early = np.sum(valid & (delay < 0))
            median = round(np.median(delay[valid])) if np.any(valid) else '-'
            rate = calls.sum()*4/sizes[idx].sum()
            missed = np.sum((hits==0) & (peak>=.9))
            print(f' | {key} {np.count_nonzero(hits)} ({hits.sum():g} events), {early}, {median}, {rate:.2f}, {missed}', end='')
        if kind.endswith('/hey_cherry') or kind.endswith('/similar'):
            for key,table in tables.items():
                counts = (table[idx,0].reshape(-1,4)>0).sum(axis=1)
                print(f' | {key} phases 0..4: {np.bincount(counts,minlength=5)}',end='')
        print()


MAKE = r"""D=edge-impulse-sdk
FLAGS=-std=gnu++17 -O2 -w -ffunction-sections -fdata-sections -I. -Imodel_wakeword -I$(D) -I$(D)/third_party/flatbuffers/include -I$(D)/third_party/gemmlowp -I$(D)/third_party/ruy -DEI_PORTING_POSIX=1 -DEIDSP_USE_ESP_DSP=0 -DEI_IMPULSE_RESULT_CLASSIFICATION_IS_STATICALLY_ALLOCATED=0
T=$(D)/tensorflow/lite
SRC=$(shell find $(D)/dsp $(D)/classifier $(D)/porting/posix model_wakeword/tflite-model -name '*.cpp') $(wildcard $(T)/core/api/*.cc $(T)/kernels/*.cc $(T)/kernels/internal/*.cc $(T)/micro/*.cc $(T)/micro/kernels/conv*.cc $(T)/micro/kernels/pooling*.cc $(T)/micro/kernels/reshape*.cc $(T)/micro/kernels/fully_connected*.cc $(T)/micro/kernels/softmax*.cc $(T)/micro/kernels/kernel_util*.cc $(T)/micro/kernels/micro_ops.cc $(T)/micro/memory_planner/*.cc $(T)/schema/*.cc $(T)/c/*.c)
OBJ=$(addsuffix .o,$(SRC))
all: $(OBJ)
$(OBJ): %.o: %
	g++ $(FLAGS) -c $< -o $@
%_bench: %/main.cpp $(OBJ)
	g++ $(FLAGS) -I$* $< $(OBJ) -Wl,--gc-sections -o $@
"""
HARNESS = r"""#include <cstdio>
#include <cstdint>
static int64_t now_us;
static unsigned calls;
static int64_t esp_timer_get_time() {return now_us;}
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGD(...) ((void)0)
#define ESP_LOGE(tag,...) do {fprintf(stderr,__VA_ARGS__);exit(3);} while(0)
#define heap_caps_malloc(size,flags) malloc(size)
#include "ei_wakeword.cpp"
static int16_t direct_pcm[16000];
static int get_direct(size_t offset,size_t len,float *out) {
    for(size_t j=0;j<len;j++) out[j]=direct_pcm[offset+j];
    return 0;
}
int main(int argc, char **argv) {
    if(argc!=3 || !ei_wakeword_init()) return 1;
    FILE *in=fopen(argv[1],"rb"), *out=fopen(argv[2],"w");
    if(!in || !out) return 2;
    int16_t pcm[4000];
    int32_t n;
    while(fread(&n,4,1,in)==1) {
        ei_wakeword_reset();
        if(n==-1) {
            if(fread(direct_pcm,sizeof direct_pcm,1,in)!=1) return 5;
            signal_t signal{};
            signal.total_length=16000;
            signal.get_data=get_direct;
            ei_impulse_result_t result{};
            if(run_classifier(&ModelWakeWord::ei_default_impulse,&signal,&result,false)!=EI_IMPULSE_OK) return 6;
            int best=0;
            for(int j=1;j<4;j++)
                if(result.classification[j].value>result.classification[best].value) best=j;
            fprintf(out,"%d,0,0,%f\n",best,result.classification[0].value);
            continue;
        }
        float peak=0;
        unsigned hits=0, first=0;
        calls=0;
        for(int i=1;i<=n;i++) {
            int mask=fgetc(in), ambient=fgetc(in);
            if(ambient<0 || fread(pcm,sizeof pcm,1,in)!=1) return 4;
            mask = (mask >> VAD_SHIFT) & 15;
            float score=0; const char *label=nullptr;
            now_us+=250000;
            if(ei_wakeword_process_slice(pcm,4000,ambient,mask,&score,&label)) {
                if(!hits++) first=i;
                ei_wakeword_reset();
            }
            if(score>peak) peak=score;
        }
        fprintf(out,"%u,%u,%u,%f\n",hits,first,calls,peak);
    }
    return fclose(out);
}"""


def stage(folder, ref):
    # Compile actual detector sources. Only substitute platform services
    # and instrument inference count in the temporary copy.
    (folder/'include').mkdir(parents=True)
    for name in ('esp_log.h', 'esp_heap_caps.h', 'esp_timer.h'):
        (folder/name).touch()
    for name in ('include/ei_wrapper.h', 'ei_wakeword.cpp', 'wake_evidence.h'):
        if ref:
            spec = f'{ref}:./{name}'
            result = subprocess.run(['git', 'show', spec], cwd=EI, capture_output=True)
            if result.returncode and name == 'wake_evidence.h':
                continue
            result.check_returncode()
            src = result.stdout.decode('utf8')
        else:
            src = (EI/name).read_text(encoding='utf8')
        if name == 'ei_wakeword.cpp':
            needle = 'EI_IMPULSE_ERROR err = run_inference('
            if src.count(needle) != 1:
                raise ValueError('Check inference instrumentation for this revision')
            src = src.replace(needle, '++calls;\n    '+needle)
        (folder/name).write_text(src, encoding='utf8', newline='\n')
    header = (folder/'include/ei_wrapper.h').read_text(encoding='utf8')
    shift = 0 if ref else 4
    (folder/'main.cpp').write_text(HARNESS.replace('VAD_SHIFT', str(shift)), newline='\n')
    if 'ei_wakeword_vad_gain(' not in header:
        return 0, 3
    evidence = (folder/'wake_evidence.h').read_text(encoding='utf8')
    cap = re.search(r'baseline\s*=\s*3,\s*maximum\s*=\s*(\d+)', evidence)
    if not cap:
        raise ValueError('Check VAD gain settings for this revision')
    return (3 if 'arm_bins = quiet_frames' in evidence else 8), int(cap[1])


def replay(work, linux):
    def path(p):
        if not linux:
            return shlex.quote(str(p))
        return shlex.quote(subprocess.check_output(
            linux+['wslpath','-u',p.as_posix()], text=True).strip())

    # Place build objects on the Linux filesystem. Each version uses the
    # same compiled SDK, model and PCM, selecting its own WebRTC mask.
    script = f"""set -eu
work={path(work)}
ei={path(EI)}
d=$(mktemp -d /tmp/wake-replay.XXXXXXXX)
trap 'case "$d" in /tmp/wake-replay.????????) rm -rf -- "$d";; esac' EXIT
cd "$d"
cp -r "$ei/edge-impulse-sdk" "$ei/model_wakeword" "$work/base" "$work/current" "$work/Makefile" "$work/audio" .
make -r -s -j4 base_bench current_bench
./base_bench audio "$work/base.csv" &
pid=$!
./current_bench audio "$work/current.csv"
wait "$pid"
"""
    subprocess.run(linux+['bash','-s'], input=script.encode(), check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--export',type=Path,help='Edge Impulse export folder containing info.labels')
    parser.add_argument('--base', default='b27ffcb', help='Trusted local git revision with the same wake model and SDK')
    parser.add_argument('--distro', default='Ubuntu-22.04', help='WSL distribution on Windows')
    args = parser.parse_args()
    rev = subprocess.check_output(['git','rev-parse','--verify','--end-of-options',
                                   args.base+'^{commit}'], cwd=EI, text=True).strip()
    subprocess.run(['git','diff','--exit-code','--quiet',rev,'--','model_wakeword','edge-impulse-sdk'],
                   cwd=EI, check=True)
    linux = ['wsl.exe','-d',args.distro,'--exec'] if os.name == 'nt' else []
    with tempfile.TemporaryDirectory(prefix='wake-replay-') as tmp:
        work = Path(tmp)
        vad_settings = (stage(work/'base',rev), stage(work/'current',None))
        (work/'Makefile').write_text(MAKE, newline='\n')
        rows = encode(work/'audio', export_cases(args.export) if args.export else cases(), vad_settings)
        if not rows or not any(r[0] in ('wake','training/hey_cherry','testing/hey_cherry') for r in rows):
            raise ValueError('Missing wake recordings')
        print(f'Base {rev} vs working tree, {len(rows)} trials. Fixed ambient=15, WebRTC mode 3.')
        replay(work, linux)
        report(rows, {v: np.loadtxt(work/(v+'.csv'), delimiter=',')
                      for v in ('base','current')})


if __name__ == '__main__':
    main()
