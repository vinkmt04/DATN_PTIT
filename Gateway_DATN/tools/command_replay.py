"""Replay the gateway Model 2 (local command) pipeline offline.
Run from the repo with Python 3.11, numpy, scipy and webrtcvad-wheels.
Requires Linux g++/make (or WSL on Windows).
Generated audio, model objects and executables live only in temporary directories.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile
import wave

import numpy as np
from scipy.signal import lfilter
import webrtcvad

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'dataset_tools'
EI = ROOT / 'components/edge_impulse'
RATE = 16000
CHUNK = 960  # 60ms @ 16kHz
WIN = 19200  # 1.2s @ 16kHz

LABELS = ('bat_cong_tac', 'bat_den', 'noise', 'tat_cong_tac', 'tat_den', 'unknown')
CMD_LABELS = ('bat_cong_tac', 'bat_den', 'tat_cong_tac', 'tat_den')


def read_wav(p):
    with wave.open(str(p)) as w:
        if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (RATE, 1, 2):
            raise ValueError(f'Expected mono PCM16 at 16 kHz: {p}')
        return np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(float)


def dc_filter(x):
    return lfilter([.96722728, -1.93445457, .96722728], [1, -1.93338092, .93552890], x)


def export_cases(root, include_room=True):
    files = json.loads((root / 'info.labels').read_text(encoding='utf8'))['files']
    noise_candidates = sorted((DATA / 'dataset/noise').glob('*.wav'))
    room = dc_filter(read_wav(noise_candidates[-1])) if (include_room and noise_candidates) else None
    rng = np.random.default_rng(2026)

    seen = set()
    for item in sorted(files, key=lambda f: f['path']):
        label = item['label']['label']
        path = (root / item['path']).resolve()
        if label not in LABELS or not path.is_relative_to(root.resolve()):
            continue
        x = read_wav(path)
        digest = hashlib.sha256(x.tobytes()).digest()
        if digest in seen:
            continue
        seen.add(digest)

        # 1. Direct classification on the exported clip (zero-padded to 19200 if shorter)
        if len(x) <= WIN + 2:
            buf = np.zeros(WIN, dtype=float)
            n = min(len(x), WIN)
            buf[:n] = x[:n]
            yield f'direct/{label}', buf, label

        # 2. Streaming trials (simulating post-Ding listening with lead silence + trailing silence)
        if label in CMD_LABELS:
            # Test 2 lead alignments: fast speaker (180ms after ding) and normal speaker (600ms after ding)
            for lead_ms in (180, 600):
                lead = lead_ms * 16
                y = np.pad(x, (lead, 24000))
                yield f'stream/{label}', y, label
            if room is not None:
                # Room noise stress test (gateway RMS ~280, room floor ~45)
                scale = 280.0 / max(np.std(x), 1.0)
                y = np.pad(x * scale, (600 * 16, 24000))
                start = rng.integers(0, len(room) - len(y))
                n = room[start:start + len(y)]
                y_noisy = y + n * (45.0 / max(1.0, np.std(n)))
                yield f'room/{label}', y_noisy, label
        elif label == 'unknown':
            # Short unknown clips padded as a spoken utterance
            if len(x) <= 32000:
                y = np.pad(x, (480 * 16, 24000))
                yield 'stream/unknown', y, 'unknown'
            else:
                # Slice long unknown recordings into 2.5s segments
                for off in range(0, min(len(x) - 32000, 160000), 32000):
                    y = np.pad(x[off:off + 32000], (480 * 16, 24000))
                    yield 'stream/unknown', y, 'unknown'
        elif label == 'noise':
            # Test noise segments up to 3s
            y = x[:48000] if len(x) >= 48000 else np.pad(x, (0, 48000 - len(x)))
            yield 'stream/noise', y, 'noise'


def encode(path, trials):
    rows = []
    with path.open('wb') as f:
        for kind, x, expected in trials:
            if kind.startswith('direct/'):
                rows.append((kind, expected))
                f.write(struct.pack('<i', -1))
                f.write(np.clip(x, -32768, 32767).astype('<i2').tobytes())
                continue
            y = dc_filter(np.clip(x, -32768, 32767))
            pad_rem = (-len(y)) % CHUNK
            pcm = np.clip(np.pad(y, (0, pad_rem)), -32768, 32767).astype('<i2').reshape(-1, CHUNK)
            # WebRTC VAD mode 3 with x4 pre-gain (matching audio_hal.c)
            vad_raw = webrtcvad.Vad(3)
            vad_inst = webrtcvad.Vad(3)
            rows.append((kind, expected))
            f.write(struct.pack('<i', len(pcm)))
            for chunk in pcm:
                samples = np.clip(chunk.astype(np.int32) * 4, -32767, 32767).astype('<i2')
                # 960 samples = two 30ms (480-sample) frames
                f0 = samples[:480].tobytes()
                f1 = samples[480:960].tobytes()
                raw_v = int(vad_raw.is_speech(f0, RATE) or vad_raw.is_speech(f1, RATE))
                inst_v = int(vad_inst.is_speech(f0, RATE) or vad_inst.is_speech(f1, RATE))
                flags = raw_v | (inst_v << 1)
                f.write(bytes((flags, 20)))  # ambient=20
                f.write(chunk.tobytes())
    return rows


MAKE = r"""D=edge-impulse-sdk
FLAGS=-std=gnu++17 -O2 -w -ffunction-sections -fdata-sections -I. -Imodel_command -I$(D) -I$(D)/third_party/flatbuffers/include -I$(D)/third_party/gemmlowp -I$(D)/third_party/ruy -DEI_PORTING_POSIX=1 -DEIDSP_USE_ESP_DSP=0 -DEI_IMPULSE_RESULT_CLASSIFICATION_IS_STATICALLY_ALLOCATED=0
T=$(D)/tensorflow/lite
SRC=$(shell find $(D)/dsp $(D)/classifier $(D)/porting/posix model_command/tflite-model -name '*.cpp') $(wildcard $(T)/core/api/*.cc $(T)/kernels/*.cc $(T)/kernels/internal/*.cc $(T)/micro/*.cc $(T)/micro/kernels/conv*.cc $(T)/micro/kernels/pooling*.cc $(T)/micro/kernels/reshape*.cc $(T)/micro/kernels/fully_connected*.cc $(T)/micro/kernels/softmax*.cc $(T)/micro/kernels/kernel_util*.cc $(T)/micro/kernels/micro_ops.cc $(T)/micro/memory_planner/*.cc $(T)/schema/*.cc $(T)/c/*.c)
OBJ=$(addsuffix .o,$(SRC))
all: $(OBJ)
$(OBJ): %.o: %
	g++ $(FLAGS) -c $< -o $@
cmd_bench: main.cpp $(OBJ)
	g++ $(FLAGS) $< $(OBJ) -Wl,--gc-sections -o $@
"""

HARNESS = r"""#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGD(...) ((void)0)
#define ESP_LOGE(tag,...) do {fprintf(stderr,__VA_ARGS__);exit(3);} while(0)
#define heap_caps_malloc(size,flags) malloc(size)
#include "ei_command.cpp"

static const char *LABELS[6] = {"bat_cong_tac", "bat_den", "noise", "tat_cong_tac", "tat_den", "unknown"};
static int label_idx(const char *s) {
    if (!s) return 5;
    for (int i = 0; i < 6; ++i) if (!strcmp(s, LABELS[i])) return i;
    return 5;
}
static int chunk_rms(const int16_t *p, int n) {
    int64_t s = 0;
    for (int i = 0; i < n; ++i) s += (int64_t)p[i] * p[i];
    return (int)sqrt((double)s / n);
}

// ---------- Mode 0: b27ffcb (fast 1.5s / early 1.2s+360ms, centroid 3-slice early-exit) ----------
static int run_b27ffcb(const int16_t *pcm, const uint8_t *flags, int nchunks, int ambient, int *out_lat_ms, int *out_calls) {
    const int CHUNK = 960;
    const int PREROLL = 8;
    const int BUF_CHUNKS = 25; // 24000 samples = 1.5s
    int16_t preroll[PREROLL][CHUNK] = {{0}};
    uint8_t preroll_w[PREROLL] = {0};
    int16_t snap[24000] = {0};
    int16_t centered[19200] = {0};
    uint8_t snap_w[BUF_CHUNKS] = {0};

    float noise_ema = (float)ambient, speech_ema = fmaxf(noise_ema * 3.0f, 120.0f);
    int streak = 0, sil = 0, sil_target = 20, pre_cnt = 0, pre_idx = 0;
    bool started = false;
    int captured = 0, voice_start_chunk = 0, dispatch_chunk = 0;

    for (int c = 0; c < nchunks; ++c) {
        const int16_t *ch = pcm + c * CHUNK;
        int rms = chunk_rms(ch, CHUNK);
        bool webrtc = started ? ((flags[c] & 2) != 0) : ((flags[c] & 1) != 0);
        float noise_gate = noise_ema * 1.65f + 22.0f;
        float rel_gate = speech_ema * 0.22f;
        float vthresh = fmaxf(noise_gate, rel_gate);
        bool has_voice = false;
        if (!started) {
            float sthresh = fmaxf(noise_ema * 1.75f + 28.0f, 65.0f);
            has_voice = webrtc && rms >= sthresh;
            memcpy(preroll[pre_idx], ch, sizeof(int16_t) * CHUNK);
            preroll_w[pre_idx] = webrtc ? 1 : 0;
            pre_idx = (pre_idx + 1) % PREROLL;
            if (pre_cnt < PREROLL) pre_cnt++;
            streak = has_voice ? streak + 1 : 0;
            if (streak >= 3) {
                started = true;
                voice_start_chunk = c - 2;
                sil = 0;
                speech_ema = fmaxf((float)rms, 80.0f);
                int start_i = (pre_idx - pre_cnt + PREROLL) % PREROLL;
                for (int p = 0; p < pre_cnt && captured + CHUNK <= 24000; ++p) {
                    int cp = (start_i + p) % PREROLL;
                    snap_w[captured / CHUNK] = preroll_w[cp];
                    memcpy(snap + captured, preroll[cp], CHUNK * sizeof(int16_t));
                    captured += CHUNK;
                }
            }
        } else {
            has_voice = webrtc && rms >= vthresh;
            streak = has_voice ? streak + 1 : 0;
            if (streak >= 2) {
                sil = 0;
                speech_ema = fmaxf(80.0f, speech_ema * 0.85f + rms * 0.15f);
            } else {
                sil++;
            }
            if (captured + CHUNK <= 24000) {
                snap_w[captured / CHUNK] = webrtc ? 1 : 0;
                memcpy(snap + captured, ch, CHUNK * sizeof(int16_t));
                captured += CHUNK;
            }
        }
        if (!has_voice && !webrtc) {
            if (rms < noise_ema) noise_ema = noise_ema * 0.85f + rms * 0.15f;
            if (noise_ema < 15.0f) noise_ema = 15.0f;
        }
        bool early = (captured >= 19200) && (!has_voice && sil >= 6);
        if (started && (captured >= 24000 || early)) {
            dispatch_chunk = c;
            break;
        }
    }
    if (!started || captured < 960) { *out_lat_ms = 0; *out_calls = 0; return 5; }

    int num_chunks = captured / CHUNK;
    int crms[25] = {0}, max_rms = 0, wcnt = 0;
    for (int k = 0; k < num_chunks; ++k) {
        crms[k] = chunk_rms(snap + k * CHUNK, CHUNK);
        if (crms[k] > max_rms) max_rms = crms[k];
        if (snap_w[k]) wcnt++;
    }
    int user_t = std::max((int)noise_ema * 2 + 20, (int)(max_rms * 0.32f));
    int bound_t = std::max((int)(noise_ema * 1.6f + 15.0f), (int)(max_rms * 0.18f));
    int f1 = -1, l1 = -1, bf = -1, bl = -1, tot = 0, tail = 0, sg = 0, bsg = 0;
    bool mc = false, bc = false;
    for (int k = 0; k < num_chunks; ++k) {
        if (crms[k] >= bound_t) { if (bf < 0) bf = k; if (!bc) bl = k; bsg = 0; }
        else if (bf >= 0 && ++bsg >= 3) bc = true;
        if (crms[k] >= user_t) {
            if (f1 < 0) f1 = k; if (!mc) l1 = k; sg = 0; tot++; if (k >= 20) tail++;
        } else if (f1 >= 0 && ++sg >= 3) mc = true;
    }
    int span = (f1 >= 0 && l1 >= f1) ? (l1 - f1 + 1) : 0;
    if (num_chunks >= 25 && !mc && tail >= 3 && wcnt >= 6 && crms[23] >= user_t && crms[24] >= user_t && span >= 15) {
        *out_lat_ms = (dispatch_chunk - voice_start_chunk) * 60; *out_calls = 0; return 5;
    }
    int qchunks[25], qcnt = 0, qlim = std::max(70, (int)noise_ema * 2 + 25);
    for (int k = 0; k < num_chunks; ++k) if (crms[k] <= qlim) qchunks[qcnt++] = k;
    if (captured < 24000) {
        int pos = captured, step = 0;
        while (pos < 24000) {
            int qk = qcnt ? qchunks[step % qcnt] : (num_chunks - 1);
            const int16_t *bg = snap + qk * CHUNK;
            int n = std::min(CHUNK, 24000 - pos);
            for (int i = 0; i < n; ++i) snap[pos + i] = bg[(step & 1) ? (CHUNK - 1 - i) : i];
            pos += n; step++;
        }
    }
    int cf = (bf >= 0 && bl >= bf) ? bf : f1, cl = (bf >= 0 && bl >= bf) ? bl : l1;
    int center = 4800 + 9600;
    if (cf >= 0 && cl >= cf) {
        int64_t ws = 0, tw = 0;
        for (int k = cf; k <= cl; ++k) if (crms[k] >= bound_t) {
            int w = crms[k] - bound_t;
            ws += (int64_t)w * (k * CHUNK + CHUNK / 2); tw += w;
        }
        center = tw ? (int)(ws / tw) : ((cf * CHUNK + (cl + 1) * CHUNK) / 2);
    }
    int desired = center - 9600;
    const int16_t *ptrs[3] = {nullptr, nullptr, nullptr};
    if (desired < 0) {
        int lp = std::min(3200, -desired);
        if (qcnt) {
            int filled = 0, step = 0;
            while (filled < lp) {
                const int16_t *bg = snap + qchunks[step % qcnt] * CHUNK;
                int n = std::min(CHUNK, lp - filled);
                for (int i = 0; i < n; ++i) centered[filled + i] = bg[(step & 1) ? (CHUNK - 1 - i) : i];
                filled += n; step++;
            }
        } else memset(centered, 0, lp * sizeof(int16_t));
        memcpy(centered + lp, snap, (19200 - lp) * sizeof(int16_t));
        ptrs[0] = centered; ptrs[1] = snap; ptrs[2] = snap + 2000;
    } else {
        int s1 = std::min(4800, desired);
        int s2 = std::clamp(s1 <= 2400 ? s1 + 2400 : s1 - 2400, 0, 4800);
        int s3 = std::clamp(s1 >= 1600 ? s1 - 1800 : s1 + 4800, 0, 4800);
        ptrs[0] = snap + s1;
        if (s2 != s1) ptrs[1] = snap + s2;
        if (s3 != s1 && s3 != s2) ptrs[2] = snap + s3;
    }
    int calls = 0;
    for (int s = 0; s < 3; ++s) {
        if (!ptrs[s]) continue;
        ei_command_result_t r;
        calls++;
        if (ei_command_classify(ptrs[s], 19200, &r) && r.matched) {
            *out_lat_ms = (dispatch_chunk - voice_start_chunk) * 60 + calls * 560;
            *out_calls = calls;
            return label_idx(r.label);
        }
    }
    *out_lat_ms = (dispatch_chunk - voice_start_chunk) * 60 + calls * 560;
    *out_calls = calls;
    return 5;
}

// ---------- Mode 1: HEAD (wait silence_target, onset-anchored 3-slice + short_view + cmd_vote) ----------
static int run_head(const int16_t *pcm, const uint8_t *flags, int nchunks, int ambient, int *out_lat_ms, int *out_calls) {
    const int CHUNK = 960;
    const int PREROLL = 8;
    const int BUF_CHUNKS = 34; // 32640 samples
    int16_t preroll[PREROLL][CHUNK] = {{0}};
    uint8_t preroll_w[PREROLL] = {0};
    int16_t snap[32640] = {0};
    int16_t centered[19200] = {0};
    uint8_t snap_w[BUF_CHUNKS] = {0};

    float noise_ema = (float)ambient, speech_ema = fmaxf(noise_ema * 3.0f, 120.0f);
    int streak = 0, sil = 0, sil_target = 20, pre_cnt = 0, pre_idx = 0;
    bool started = false;
    int captured = 0, elapsed_onset = 0, voice_start_chunk = 0, dispatch_chunk = 0;

    for (int c = 0; c < nchunks; ++c) {
        const int16_t *ch = pcm + c * CHUNK;
        int rms = chunk_rms(ch, CHUNK);
        bool webrtc = started ? ((flags[c] & 2) != 0) : ((flags[c] & 1) != 0);
        float noise_gate = noise_ema * 1.65f + 22.0f;
        float rel_gate = speech_ema * 0.22f;
        float vthresh = fmaxf(noise_gate, rel_gate);
        bool has_voice = false;
        if (!started) {
            float sthresh = fmaxf(noise_ema * 1.75f + 28.0f, 65.0f);
            has_voice = webrtc && rms >= sthresh;
            memcpy(preroll[pre_idx], ch, sizeof(int16_t) * CHUNK);
            preroll_w[pre_idx] = webrtc ? 1 : 0;
            pre_idx = (pre_idx + 1) % PREROLL;
            if (pre_cnt < PREROLL) pre_cnt++;
            streak = has_voice ? streak + 1 : 0;
            if (streak >= 3) {
                started = true;
                voice_start_chunk = c - 2;
                elapsed_onset = 3 * CHUNK;
                sil = 0;
                speech_ema = fmaxf((float)rms, 80.0f);
                int start_i = (pre_idx - pre_cnt + PREROLL) % PREROLL;
                for (int p = 0; p < pre_cnt && captured + CHUNK <= 32640; ++p) {
                    int cp = (start_i + p) % PREROLL;
                    snap_w[captured / CHUNK] = preroll_w[cp];
                    memcpy(snap + captured, preroll[cp], CHUNK * sizeof(int16_t));
                    captured += CHUNK;
                }
            }
        } else {
            float resume_gate = fmaxf(vthresh, noise_ema * 1.75f + 38.0f);
            has_voice = webrtc && rms >= (sil >= 4 ? resume_gate : vthresh);
            streak = has_voice ? streak + 1 : 0;
            if (streak >= (sil >= 4 ? 3 : 2)) {
                sil = 0; sil_target = 15;
                speech_ema = fmaxf(80.0f, speech_ema * 0.85f + rms * 0.15f);
            } else {
                sil++;
                if (has_voice || rms >= vthresh) sil_target = 20;
            }
            if (captured + CHUNK <= 32640) {
                snap_w[captured / CHUNK] = webrtc ? 1 : 0;
                memcpy(snap + captured, ch, CHUNK * sizeof(int16_t));
                captured += CHUNK;
            }
            elapsed_onset += CHUNK;
        }
        if (!has_voice && !webrtc) {
            if (rms < noise_ema) noise_ema = noise_ema * 0.85f + rms * 0.15f;
            if (noise_ema < 15.0f) noise_ema = 15.0f;
        }
        if (started && has_voice && (elapsed_onset > 24000 || captured >= 32640)) {
            *out_lat_ms = (c - voice_start_chunk) * 60; *out_calls = 0; return 5; // LOCAL_BYPASS
        }
        if (started && sil >= sil_target) {
            dispatch_chunk = c;
            break;
        }
    }
    if (!started || !dispatch_chunk) { *out_lat_ms = 0; *out_calls = 0; return 5; }

    int num_chunks = captured / CHUNK;
    int crms[34] = {0}, peak = 0;
    for (int k = 0; k < num_chunks; ++k) {
        crms[k] = chunk_rms(snap + k * CHUNK, CHUNK);
        if (crms[k] > peak) peak = crms[k];
    }
    int gate = std::max((int)noise_ema * 16 / 10 + 15, peak * 18 / 100);
    int first = num_chunks, last = -1, voiced = 0, quiet = -1;
    for (int k = 0; k < num_chunks; ++k) {
        if (crms[k] < gate) { if (quiet < 0 || crms[k] < crms[quiet]) quiet = k; continue; }
        if (first == num_chunks) first = k;
        last = k;
        if (snap_w[k]) voiced++;
    }
    int vbegin = first * CHUNK, vend = (last + 1) * CHUNK;
    int pad_limit = quiet >= 0 ? 3200 : 0;
    int lo = std::max(-pad_limit, vend - 19200);
    int hi = std::clamp(vbegin - CHUNK, 0, captured - 19200);
    int leads[3] = {5, 7, 3};
    int offs[3], cnt = 0;
    if (first < 8 && voiced >= 3 && lo <= hi) {
        for (int i = 0; i < 3; ++i) {
            int off = std::clamp(vbegin - leads[i] * CHUNK, lo, hi);
            bool dist = true;
            for (int j = 0; j < cnt; ++j) if (abs(off - offs[j]) < CHUNK) dist = false;
            if (dist) offs[cnt++] = off;
        }
    }
    const char *v_label = nullptr, *v_cand = nullptr;
    int support = 0, strong_m = 0, calls = 0;
    float best_conf = 0;
    bool conflict = false, strong_comp = false;
    for (int s = 0; s < cnt; ++s) {
        int off = offs[s];
        bool short_v = (s > 0 && vend + CHUNK / 2 <= off + 16000);
        int real_len = short_v ? 16000 : 19200;
        int pad = off < 0 ? -off : 0;
        const int16_t *win = snap + (off + pad);
        if (pad || short_v) {
            if (pad) {
                const int16_t *bg = snap + quiet * CHUNK;
                for (int i = 0; i < pad; ++i) centered[i] = bg[i % CHUNK];
            }
            memcpy(centered + pad, win, (real_len - pad) * sizeof(int16_t));
            if (short_v) memset(centered + real_len, 0, (19200 - real_len) * sizeof(int16_t));
            win = centered;
        }
        ei_command_result_t r;
        calls++;
        if (!ei_command_classify(win, 19200, &r)) break;
        if (r.command && r.command_score >= 0.35f) {
            if (v_cand && strcmp(v_cand, r.command) != 0) conflict = true;
            else v_cand = r.command;
        }
        if (conflict) break;
        if (r.command && r.command_score >= 0.50f) support++;
        bool comp = !pad && !short_v;
        if (r.matched) {
            if (comp && r.confidence >= 0.90f) strong_m++;
            if (comp && r.confidence >= 0.95f) strong_comp = true;
            if (r.confidence > best_conf) { best_conf = r.confidence; v_label = r.label; }
        }
        if (strong_m >= 2) break;
    }
    *out_lat_ms = (dispatch_chunk - voice_start_chunk) * 60 + calls * 560;
    *out_calls = calls;
    if (!conflict && ((support >= 2 && best_conf >= 0.85f) || strong_comp) && v_label) {
        return label_idx(v_label);
    }
    return 5;
}

// ---------- Mode 2: CANDIDATE (fast 1.5s / early 1.2s+300ms, centroid-aligned 3-slice + 2-slice consensus & conflict veto) ----------
static int run_candidate(const int16_t *pcm, const uint8_t *flags, int nchunks, int ambient, int *out_lat_ms, int *out_calls) {
    const int CHUNK = 960;
    const int PREROLL = 8;
    const int BUF_CHUNKS = 25; // 24000 samples = 1.5s
    int16_t preroll[PREROLL][CHUNK] = {{0}};
    uint8_t preroll_w[PREROLL] = {0};
    int16_t snap[24000] = {0};
    int16_t centered[19200] = {0};
    uint8_t snap_w[BUF_CHUNKS] = {0};

    float noise_ema = (float)ambient, speech_ema = fmaxf(noise_ema * 3.0f, 120.0f);
    int streak = 0, sil = 0, pre_cnt = 0, pre_idx = 0;
    bool started = false;
    int captured = 0, voice_start_chunk = 0, dispatch_chunk = 0;

    for (int c = 0; c < nchunks; ++c) {
        const int16_t *ch = pcm + c * CHUNK;
        int rms = chunk_rms(ch, CHUNK);
        bool webrtc = started ? ((flags[c] & 2) != 0) : ((flags[c] & 1) != 0);
        float noise_gate = noise_ema * 1.65f + 22.0f;
        float rel_gate = speech_ema * 0.22f;
        float vthresh = fmaxf(noise_gate, rel_gate);
        bool has_voice = false;
        if (!started) {
            float sthresh = fmaxf(noise_ema * 1.75f + 28.0f, 65.0f);
            has_voice = webrtc && rms >= sthresh;
            memcpy(preroll[pre_idx], ch, sizeof(int16_t) * CHUNK);
            preroll_w[pre_idx] = webrtc ? 1 : 0;
            pre_idx = (pre_idx + 1) % PREROLL;
            if (pre_cnt < PREROLL) pre_cnt++;
            streak = has_voice ? streak + 1 : 0;
            if (streak >= 3) {
                started = true;
                voice_start_chunk = c - 2;
                sil = 0;
                speech_ema = fmaxf((float)rms, 80.0f);
                int start_i = (pre_idx - pre_cnt + PREROLL) % PREROLL;
                for (int p = 0; p < pre_cnt && captured + CHUNK <= 24000; ++p) {
                    int cp = (start_i + p) % PREROLL;
                    snap_w[captured / CHUNK] = preroll_w[cp];
                    memcpy(snap + captured, preroll[cp], CHUNK * sizeof(int16_t));
                    captured += CHUNK;
                }
            }
        } else {
            has_voice = webrtc && rms >= vthresh;
            streak = has_voice ? streak + 1 : 0;
            if (streak >= 2) {
                sil = 0;
                speech_ema = fmaxf(80.0f, speech_ema * 0.85f + rms * 0.15f);
            } else {
                sil++;
            }
            if (captured + CHUNK <= 24000) {
                snap_w[captured / CHUNK] = webrtc ? 1 : 0;
                memcpy(snap + captured, ch, CHUNK * sizeof(int16_t));
                captured += CHUNK;
            }
        }
        if (!has_voice && !webrtc) {
            if (rms < noise_ema) noise_ema = noise_ema * 0.85f + rms * 0.15f;
            if (noise_ema < 15.0f) noise_ema = 15.0f;
        }
        bool early = (captured >= 19200) && (!has_voice && sil >= 5);
        if (started && (captured >= 24000 || early)) {
            dispatch_chunk = c;
            break;
        }
    }
    if (!started || captured < 960) { *out_lat_ms = 0; *out_calls = 0; return 5; }

    int num_chunks = captured / CHUNK;
    int crms[25] = {0}, max_rms = 0, wcnt = 0;
    for (int k = 0; k < num_chunks; ++k) {
        crms[k] = chunk_rms(snap + k * CHUNK, CHUNK);
        if (crms[k] > max_rms) max_rms = crms[k];
        if (snap_w[k]) wcnt++;
    }
    int user_t = std::max((int)noise_ema * 2 + 20, (int)(max_rms * 0.32f));
    int bound_t = std::max((int)(noise_ema * 1.6f + 15.0f), (int)(max_rms * 0.18f));
    int f1 = -1, l1 = -1, bf = -1, bl = -1, tot = 0, tail = 0, sg = 0, bsg = 0;
    bool mc = false, bc = false;
    for (int k = 0; k < num_chunks; ++k) {
        if (crms[k] >= bound_t) { if (bf < 0) bf = k; if (!bc) bl = k; bsg = 0; }
        else if (bf >= 0 && ++bsg >= 3) bc = true;
        if (crms[k] >= user_t) {
            if (f1 < 0) f1 = k; if (!mc) l1 = k; sg = 0; tot++; if (k >= 20) tail++;
        } else if (f1 >= 0 && ++sg >= 3) mc = true;
    }
    int span = (f1 >= 0 && l1 >= f1) ? (l1 - f1 + 1) : 0;
    if (num_chunks >= 25 && !mc && tail >= 3 && wcnt >= 6 && crms[23] >= user_t && crms[24] >= user_t && span >= 15) {
        *out_lat_ms = (dispatch_chunk - voice_start_chunk) * 60; *out_calls = 0; return 5;
    }
    int qchunks[25], qcnt = 0, qlim = std::max(70, (int)noise_ema * 2 + 25);
    for (int k = 0; k < num_chunks; ++k) if (crms[k] <= qlim) qchunks[qcnt++] = k;
    if (captured < 24000) {
        int pos = captured, step = 0;
        while (pos < 24000) {
            int qk = qcnt ? qchunks[step % qcnt] : (num_chunks - 1);
            const int16_t *bg = snap + qk * CHUNK;
            int n = std::min(CHUNK, 24000 - pos);
            for (int i = 0; i < n; ++i) snap[pos + i] = bg[(step & 1) ? (CHUNK - 1 - i) : i];
            pos += n; step++;
        }
    }
    int cf = (bf >= 0 && bl >= bf) ? bf : f1, cl = (bf >= 0 && bl >= bf) ? bl : l1;
    int center = 4800 + 9600;
    if (cf >= 0 && cl >= cf) {
        int64_t ws = 0, tw = 0;
        for (int k = cf; k <= cl; ++k) if (crms[k] >= bound_t) {
            int w = crms[k] - bound_t;
            ws += (int64_t)w * (k * CHUNK + CHUNK / 2); tw += w;
        }
        center = tw ? (int)(ws / tw) : ((cf * CHUNK + (cl + 1) * CHUNK) / 2);
    }
    int desired = center - 9600;
    const int16_t *ptrs[3] = {nullptr, nullptr, nullptr};
    if (desired < 0) {
        int lp = std::min(2400, -desired);
        if (qcnt) {
            int filled = 0, step = 0;
            while (filled < lp) {
                const int16_t *bg = snap + qchunks[step % qcnt] * CHUNK;
                int n = std::min(CHUNK, lp - filled);
                for (int i = 0; i < n; ++i) centered[filled + i] = bg[(step & 1) ? (CHUNK - 1 - i) : i];
                filled += n; step++;
            }
        } else memset(centered, 0, lp * sizeof(int16_t));
        memcpy(centered + lp, snap, (19200 - lp) * sizeof(int16_t));
        ptrs[0] = centered; ptrs[1] = snap; ptrs[2] = snap + 1920;
    } else {
        int s1 = std::min(4800, desired);
        int s2 = std::clamp(s1 <= 2400 ? s1 + 1920 : s1 - 1920, 0, 4800);
        int s3 = std::clamp(s1 >= 1920 ? s1 - 1920 : s1 + 3840, 0, 4800);
        if (s3 == s2) s3 = std::clamp(s1 + 1920, 0, 4800);
        ptrs[0] = snap + s1;
        if (s2 != s1) ptrs[1] = snap + s2;
        if (s3 != s1 && s3 != s2) ptrs[2] = snap + s3;
    }

    // Strict multi-slice consensus: require 2 agreeing slices with no command conflict
    const char *cand = nullptr;
    int agree = 0, strong_agree = 0, calls = 0;
    float best_conf = 0.0f, sum_conf = 0.0f;
    bool conflict = false;
    for (int s = 0; s < 3; ++s) {
        if (!ptrs[s]) continue;
        ei_command_result_t r;
        calls++;
        if (!ei_command_classify(ptrs[s], 19200, &r)) break;
        if (r.command && r.command_score >= 0.50f) {
            if (cand && strcmp(cand, r.command) != 0) { conflict = true; break; }
            cand = r.command;
            agree++;
            sum_conf += r.command_score;
            if (r.matched && r.confidence >= 0.85f) strong_agree++;
            if (r.matched && r.confidence > best_conf) best_conf = r.confidence;
        }
        if (strong_agree >= 2) break; // Fast exit after 2 strong agreeing slices (~1.1s)!
    }
    *out_lat_ms = (dispatch_chunk - voice_start_chunk) * 60 + calls * 560;
    *out_calls = calls;
    if (!conflict && cand && agree >= 2 && best_conf >= 0.85f && (sum_conf / agree) >= 0.75f) {
        return label_idx(cand);
    }
    return 5;
}

int main(int argc, char **argv) {
    if (argc != 3 || !ei_command_init()) return 1;
    FILE *in = fopen(argv[1], "rb"), *out = fopen(argv[2], "w");
    if (!in || !out) return 2;
    int32_t n;
    int16_t direct_buf[19200];
    while (fread(&n, 4, 1, in) == 1) {
        if (n == -1) {
            if (fread(direct_buf, sizeof(direct_buf), 1, in) != 1) return 3;
            ei_command_result_t r;
            ei_command_classify(direct_buf, 19200, &r);
            int top = label_idx(r.label);
            int matched = r.matched ? top : 5;
            fprintf(out, "%d,%d,0,1,%.4f\n", top, matched, r.confidence);
            continue;
        }
        int16_t *pcm = (int16_t *)malloc((size_t)n * 960 * sizeof(int16_t));
        uint8_t *fl = (uint8_t *)malloc((size_t)n);
        int amb = 20;
        for (int i = 0; i < n; ++i) {
            int f = fgetc(in);
            amb = fgetc(in);
            fl[i] = (uint8_t)f;
            if (fread(pcm + i * 960, 960 * sizeof(int16_t), 1, in) != 1) return 4;
        }
        int lat0 = 0, calls0 = 0, lat1 = 0, calls1 = 0, lat2 = 0, calls2 = 0;
        int p0 = run_b27ffcb(pcm, fl, n, amb, &lat0, &calls0);
        int p1 = run_head(pcm, fl, n, amb, &lat1, &calls1);
        int p2 = run_candidate(pcm, fl, n, amb, &lat2, &calls2);
        fprintf(out, "%d,%d,%d,%d,%d,%d,%d,%d,%d\n", p0, lat0, calls0, p1, lat1, calls1, p2, lat2, calls2);
        free(pcm);
        free(fl);
    }
    return fclose(out);
}
"""


def run_wsl(work, linux):
    def wpath(p):
        if not linux:
            return shlex.quote(str(p))
        return shlex.quote(subprocess.check_output(
            linux + ['wslpath', '-u', p.as_posix()], text=True).strip())

    script = f"""set -eu
work={wpath(work)}
ei={wpath(EI)}
d=$(mktemp -d /tmp/cmd-replay.XXXXXXXX)
trap 'case "$d" in /tmp/cmd-replay.????????) rm -rf -- "$d";; esac' EXIT
cd "$d"
cp -r "$ei/edge-impulse-sdk" "$ei/model_command" "$ei/include" "$ei/ei_command.cpp" "$work/main.cpp" "$work/Makefile" "$work/audio" .
touch esp_log.h esp_heap_caps.h esp_timer.h
make -r -s -j4 cmd_bench
./cmd_bench audio "$work/out.csv"
"""
    subprocess.run(linux + ['bash', '-s'], input=script.encode(), check=True)


def report(rows, out_path):
    lines = out_path.read_text().strip().splitlines()
    assert len(lines) == len(rows)

    print('=== 1. DIRECT MODEL CEILING (1.0s clips zero-padded to 1.2s) ===')
    print(f'{"label":14s} {"n":4s} | {"top1_ok":7s} {"match_ok":8s} | top1 counts {LABELS}')
    by_kind = {}
    for (kind, exp), line in zip(rows, lines):
        by_kind.setdefault(kind, []).append((exp, line))

    for kind, items in by_kind.items():
        if not kind.startswith('direct/'):
            continue
        exp_idx = LABELS.index(items[0][0])
        tops = [int(l.split(',')[0]) for _, l in items]
        matches = [int(l.split(',')[1]) for _, l in items]
        c = np.bincount(tops, minlength=6)
        top_ok = sum(t == exp_idx for t in tops)
        m_ok = sum(m == exp_idx for m in matches) if items[0][0] in CMD_LABELS else sum(m == 5 for m in matches)
        print(f'{items[0][0]:14s} {len(items):4d} | {top_ok:4d}/{len(items):<2d} {m_ok:4d}/{len(items):<3d} | {c.tolist()}')

    print('\n=== 2. STREAMING PIPELINE: b27ffcb vs HEAD vs CANDIDATE ===')
    print(f'{"scenario":20s} {"n":4s} | {"b27ffcb ok/err/miss (ms)":28s} | {"HEAD ok/err/miss (ms)":28s} | {"CAND ok/err/miss (ms)":28s}')
    for kind, items in by_kind.items():
        if kind.startswith('direct/'):
            continue
        exp = items[0][0]
        exp_idx = LABELS.index(exp)
        is_cmd = exp in CMD_LABELS
        stats = []
        for mode in (0, 1, 2):
            ok = wrong = miss = 0
            lats = []
            wrong_detail = {}
            for _, l in items:
                vals = list(map(int, l.split(',')))
                pred, lat, calls = vals[mode * 3: mode * 3 + 3]
                if is_cmd:
                    if pred == exp_idx:
                        ok += 1
                        lats.append(lat)
                    elif pred == 5:
                        miss += 1
                    else:
                        wrong += 1
                        wrong_detail[LABELS[pred]] = wrong_detail.get(LABELS[pred], 0) + 1
                else:
                    if pred == 5:
                        ok += 1
                    else:
                        wrong += 1
                        wrong_detail[LABELS[pred]] = wrong_detail.get(LABELS[pred], 0) + 1
            med = f'{int(np.median(lats))}ms' if lats else '-'
            wd = f' {wrong_detail}' if wrong_detail else ''
            stats.append(f'{ok:3d}/{wrong:2d}/{miss:3d} ({med:6s}){wd}')
        print(f'{kind:20s} {len(items):4d} | {stats[0]:28s} | {stats[1]:28s} | {stats[2]}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--export', type=Path, default=DATA / 'control-export')
    parser.add_argument('--distro', default='Ubuntu-22.04')
    args = parser.parse_args()
    linux = ['wsl.exe', '-d', args.distro, '--exec'] if os.name == 'nt' else []
    with tempfile.TemporaryDirectory(prefix='cmd-replay-') as tmp:
        work = Path(tmp)
        (work / 'Makefile').write_text(MAKE, encoding='utf8', newline='\n')
        (work / 'main.cpp').write_text(HARNESS, encoding='utf8', newline='\n')
        rows = encode(work / 'audio', export_cases(args.export))
        print(f'Encoded {len(rows)} command trials from {args.export}. Running WSL g++ benchmark...')
        run_wsl(work, linux)
        report(rows, work / 'out.csv')


if __name__ == '__main__':
    main()
