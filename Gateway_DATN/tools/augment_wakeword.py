"""Build a training-only, source-grouped Edge Impulse dataset. No network or firmware changes.

Run python -B tools/augment_wakeword.py from the checkout. Import into a fresh
project and select recording_id as the validation split metadata key.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import tempfile
import zipfile

import numpy as np
from scipy.signal import butter, resample_poly, sosfilt

from augment_control_v5 import RATE, detect_speech_bounds, read_wav_i16, write_wav_i16

DATA = Path(__file__).resolve().parents[1] / "dataset_tools"
EXPORT = DATA / "heycherry-export"
MIX = ("noise.2.wav", "noise.3.wav", "noise.4.wav")


def load_recordings(extra):
    paths = sorted((DATA / "dataset" / "hey_cherry").glob("Hey_cherry.*.wav"))
    paths.extend(sorted(extra.glob("hey_cherry_75s*.wav")))
    return {p.name: read_wav_i16(p).astype("<i2").tobytes() for p in paths}


def recover_word(x, recordings):
    """Locate the export in the raw recording, then take one intact second.

    Work on a 10 ms grid relative to the original cut. Explicitly extends the
    trailing boundary with a low-threshold full-band scan so soft final '-ry'
    syllables are NEVER clipped at the 1.0 s edge.
    """
    pcm = x.astype("<i2").tobytes()
    for name, raw in recordings.items():
        pos = raw.find(pcm)
        if pos >= 0 and pos % 2 == 0:
            break
    else:
        raise ValueError("Missing exact PCM source. Check --extra-recordings.")
    hop = RATE // 100  # 160 samples = 10 ms
    anchor = pos // 2
    start = anchor - 40 * hop
    end_raw = anchor + 160 * hop
    if start < 0 or end_raw * 2 > len(raw):
        return None, "edge", 0
    region = np.frombuffer(raw, "<i2")[start:end_raw].astype(np.float64)
    region_dc = region - np.mean(region)

    # Bandpass (140-4500 Hz) for core voice + full-band (80-7500 Hz) for soft '-ry' / 'h' tails
    band = sosfilt(butter(3, [140, 4500], fs=RATE, btype="band", output="sos"), region_dc)
    full = sosfilt(butter(2, 80, fs=RATE, btype="high", output="sos"), region_dc)

    n_frames = len(region) // hop
    levels = band[:n_frames * hop].reshape(n_frames, hop).std(axis=1)
    full_levels = full[:n_frames * hop].reshape(n_frames, hop).std(axis=1)

    floor = float(np.percentile(full_levels, 15))
    peak = float(np.percentile(full_levels[40:145], 95))
    if peak < max(floor * 3.0, 200.0):
        return None, "no_voice", 0

    active = levels > max(2.3 * floor, 0.075 * peak)
    # Discard isolated spikes while keeping short pauses between syllables.
    indices = np.flatnonzero(active & (np.convolve(active, np.ones(5), "same") >= 3))
    if not indices.size:
        return None, "no_voice", 0
    # Bridge up to 240 ms gaps so 'hey' + 'cher' + 'ry' never split into separate runs.
    runs = np.split(indices, np.flatnonzero(np.diff(indices) > 24) + 1)
    word = max(runs, key=lambda a: np.count_nonzero((a >= 45) & (a < 135)))
    first, stop = int(word[0]), int(word[-1]) + 1

    # Sensitive onset & tail extension on full-band RMS to preserve soft 'h-' and fading '-ry'
    tail_thresh = max(1.8 * floor, 0.035 * peak)
    quiet_thresh = max(2.0 * floor, 0.055 * peak)
    while first > 0 and full_levels[first - 1] > tail_thresh:
        first -= 1
    # Extend stop forward across brief consonant dips (up to 120 ms) if '-ry' follows
    scan = stop
    max_scan = min(n_frames, stop + 30)
    while scan < max_scan:
        if full_levels[scan] > tail_thresh:
            stop = scan + 1
            scan += 1
        else:
            # Look ahead up to 80 ms for a soft trailing '-ry' syllable
            look = full_levels[scan:min(max_scan, scan + 8)]
            if look.size and np.max(look) > max(2.2 * floor, 0.05 * peak):
                scan += 1
            else:
                break

    span = stop - first
    if not 42 <= span <= 87 or first < 5 or stop + 8 > n_frames:
        return None, "duration_or_edge", 0

    # Center with slightly more breathing room on the right (at least 80 ms after '-ry')
    slack = 100 - span
    right_margin = max(8, (slack + 3) // 2)
    left_margin = slack - right_margin
    if left_margin < 5:
        left_margin = 5
        right_margin = slack - left_margin
    if right_margin < 8:
        return None, "duration_or_edge", 0

    left = min(max(0, first - left_margin), n_frames - 100)
    right = left + 100
    # Strict quiet-edge verification on 40 ms start/end margins (prevents ANY clipped '-ry' or 'h-')
    edge_limit = max(2.2 * floor, 0.08 * peak)
    if (first - left < 4 or right - stop < 8 or
            full_levels[left:left + 4].max() > edge_limit or
            full_levels[right - 4:right].max() > edge_limit):
        return None, "uncertain_boundary", 0

    clip = region[left * hop:right * hop].astype(float)
    return clip, name, start + left * hop


def source(item):
    name = Path(item["path"]).name.split(".wav.")[0].lower()
    label, raw = name.split(".", 1)
    if label not in ("hey_cherry", "similar", "unknown", "noise"):
        raise ValueError(name)
    if label in ("noise", "unknown") and raw.isdigit():
        return name
    return raw


def stable_background(path):
    x = read_wav_i16(path)
    x -= x.mean()
    # Reject unusually loud and transient 100 ms blocks before drawing 1s.
    block = RATE // 10
    levels = x[:len(x) // block * block].reshape(-1, block).std(axis=1)
    windows = np.lib.stride_tricks.sliding_window_view(levels, 10)
    valid = ((windows.max(axis=1) <= np.percentile(levels, 85)) &
             (windows.max(axis=1) < 3 * windows.min(axis=1)))
    starts = np.flatnonzero(valid) * block
    if not len(starts):
        raise ValueError(f"No stable background in {path}")
    return x, starts


def stretch(x, length):
    """WSOLA with fixed endpoints. Change timing only in the middle of the word."""
    hop = RATE // 100
    edge = 20 * hop
    if length < 2 * edge + hop or (length - len(x)) % hop:
        raise ValueError("Expected whole 10 ms hops and room for both endpoints")
    y = np.empty(length)
    y[:edge] = x[:edge]
    y[-edge:] = x[-edge:]
    blend = np.sin(np.linspace(0, np.pi / 2, hop)) ** 2
    ratio = (len(x) - 2 * edge) / (length - 2 * edge)
    src = edge
    # Match against the natural continuation, then overlap by one hop.
    # The last crossfade ends before the protected final 200 ms.
    for dst in range(edge, length - edge, hop):
        target = edge + round((dst - edge) * ratio)
        ref = x[src:src+hop]
        lo = max(src - hop // 2, target - hop // 2)
        hi = min(target + hop // 2, len(x) - edge - hop)
        if dst + hop == length - edge:
            lo = hi = len(x) - edge - hop
        candidates = x[lo:hi+hop]
        power = np.correlate(candidates**2, np.ones(hop), 'valid')
        corr = np.correlate(candidates, ref, 'valid') / np.sqrt(power + 1e-9)
        pos = lo + int(np.argmax(corr))
        y[dst:dst+hop] = ref + blend * (x[pos:pos+hop] - ref)
        src = pos + hop
    if not (np.array_equal(y[:edge], x[:edge]) and np.array_equal(y[-edge:], x[-edge:])):
        raise ValueError("Changed speech boundary")
    return y


def place(x, offset):
    """Shift only within space created by tempo compression. Never crop or mirror speech."""
    right = RATE - len(x) - offset
    if min(offset, right) < 0:
        raise ValueError("No room for this shift")
    y = np.zeros(RATE)
    y[offset:offset+len(x)] = x
    # Taper outside the original signal to avoid a step at either splice.
    for pad, value in ((y[:offset][::-1], x[0]), (y[offset+len(x):], x[-1])):
        n = min(len(pad), 80)
        pad[:n] = np.linspace(value, 0, n + 1)[1:]
    return y


def transform(x, kind, rng, backgrounds):
    if kind == "tempo":
        # A 6-13% shorter window leaves padding on both sides for a safe shift (>= 25 ms margin).
        length = int(rng.integers(87, 94)) * (RATE // 100)
        margin = min(400, (RATE - length) // 3)
        offset = int(rng.integers(margin, RATE - length - margin + 1))
        return place(stretch(x, length), offset), f"tempo{length}_at{offset}"
    if kind == "pitch":
        pitch = 100 + int(rng.choice([-1, 1])) * int(rng.integers(3, 8))
        # Exact rational length, so resampling does not need an end crop.
        y = resample_poly(stretch(x, pitch * (RATE // 100)), 100, pitch, padtype="line")
        return y, f"pitch{pitch}"
    if kind == "filter":
        cutoff = int(rng.integers(3000, 5101))
        return sosfilt(butter(2, cutoff, fs=RATE, output="sos"), x), f"lp{cutoff}"
    if kind != "mix":
        raise ValueError(kind)
    name = str(rng.choice(MIX))
    background, starts = backgrounds[name]
    start = int(rng.choice(starts))
    noise = background[start:start+RATE]
    snr = int(rng.integers(18, 29))
    first, last, *_ = detect_speech_bounds(x)
    scale = x[first:last].std() / (noise[first:last].std() * 10**(snr / 20))
    y = x + scale * (noise - noise.mean())
    return y, f"mix{Path(name).stem[-1]}_{start}_{snr}dB"


def generate(folder, seed, extra):
    rng = np.random.default_rng(seed)
    recordings = load_recordings(extra)
    excluded = Counter()
    backgrounds = {n: stable_background(DATA / "dataset" / "noise" / n) for n in MIX}
    items = json.loads((EXPORT / "info.labels").read_text(encoding="utf8"))["files"]
    files, seen, stats = [], set(), Counter()
    for idx, item in enumerate(sorted(items, key=lambda i: i["path"])):
        group = source(item)
        label = item["label"]["label"]
        if label == "noise" and group not in {"noise.2", "noise.3", "noise.4"}:
            continue
        if group in {"hoicham_01", "hoicham_02", "hoicham_03"}:
            label = "similar"
        category = "training"
        path = (EXPORT / item["path"]).resolve()
        if not path.is_relative_to(EXPORT.resolve()):
            raise ValueError(path)
        x = read_wav_i16(path)
        if len(x) == RATE + 1:
            x = x[:RATE]
        if label in ("hey_cherry", "similar") and len(x) != RATE:
            raise ValueError(path)
        original = "original"
        metadata = {"recording_id": group, "original_file": path.name}
        if label == "hey_cherry":
            x, recording, offset = recover_word(x, recordings)
            if x is None:
                excluded[recording] += 1
                continue
            metadata.update(recording_id=recording, start_sample=str(offset))
            original = "recut"
        kinds = [original]
        if len(x) == RATE:
            if label == "hey_cherry":
                kinds += ["tempo", "pitch", "mix", "filter"]
            elif label == "similar":
                # Cân bằng ~1:1 với hey_cherry (333 gốc + 1-2 biến thể/mẫu -> ~830 mẫu), thuần từ đồng âm
                extra_n = 2 if (idx % 2 == 0) else 1
                kinds += list(rng.choice(["tempo", "pitch", "mix", "filter"], size=extra_n, replace=False))
            elif label == "unknown" and not group.startswith("hey_cherry") and (idx % 2 == 0):
                kinds.append(str(rng.choice(["tempo", "pitch", "mix", "filter"])))
        for kind in kinds:
            y, tag = (x, kind) if kind == original else transform(x, kind, rng, backgrounds)
            if len(y) != len(x) or not np.isfinite(y).all() or y.std() < 1:
                raise ValueError((path, tag))
            if kind != original:
                y *= min(1., 30000 / np.max(np.abs(y)))
            rel = f"{category}/{label}/{label}.{idx:04d}_{tag}.wav"
            write_wav_i16(folder / rel, y)
            check = read_wav_i16(folder / rel)
            digest = hashlib.sha256(check.astype("<i2").tobytes()).digest()
            if digest in seen or np.max(np.abs(check)) >= 32767 or not np.array_equal(check, np.rint(y)):
                raise ValueError(f"Duplicate, clipping or write error: {rel}")
            seen.add(digest)
            files.append({"path": rel, "category": category,
                          "label": {"type": "label", "label": label},
                          "metadata": {**metadata, "variant": tag}})
            stats[(category, label, kind != original)] += 1
    if not stats[("training", "hey_cherry", False)]:
        raise ValueError("No usable full wake words")
    print("Excluded before augmentation:", dict(excluded))
    (folder / "info.labels").write_text(json.dumps({"version": 1, "files": files},
                                                   ensure_ascii=False, indent=2), encoding="utf8")
    for key, count in sorted(stats.items()):
        print(*key[:2], "augmented" if key[2] else "original", count)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=DATA / "heycherry_aug_v5.zip")
    parser.add_argument("--extra-recordings", type=Path, default=Path.home() / "Downloads",
                        help="Folder with the original hey_cherry_75s*.wav recordings")
    parser.add_argument("--seed", type=int, default=2026)
    args = parser.parse_args()
    if args.out.exists():
        parser.error("Output exists. Choose a new --out path.")
    with tempfile.TemporaryDirectory(prefix="wake-") as tmp:
        folder = Path(tmp)
        generate(folder, args.seed, args.extra_recordings)
        with zipfile.ZipFile(args.out, "x", zipfile.ZIP_DEFLATED) as archive:
            for path in sorted(folder.rglob("*")):
                if path.is_file():
                    archive.write(path, path.relative_to(folder))
    print(args.out)
