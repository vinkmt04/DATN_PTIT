"""Generate clean, pitch-preserving Time-Shift & Speed-Augmented WAVs from control-export
for Edge Impulse Model 2 (v5) training.

Design principles (strictly preserves genuine mic acoustics):
- NO artificial external noise mixing and NO artificial volume attenuation.
- Uses true WSOLA (Waveform Similarity Overlap-Add with cross-correlation alignment) to speed up
  speech (1.15x - 1.32x) while preserving Vietnamese tonal pitch & formant clarity.
- Uses safe boundary-aware Time-Shift (+/-90ms to +/-160ms inside 1.2s) that NEVER clips active
  syllables and fills exposed margins by seamlessly mirroring each clip's own quiet edge frames
  (avoiding digital-zero cliffs that distort MFCC CMVN).
- Also augments short `unknown` clips (1x) to preserve class balance and prevent false accepts.
- Outputs ready-to-upload WAVs named `<label>.aug_<tag>_<idx>.wav` (Edge Impulse auto-labels
  from the prefix before the first `.`) organized into per-label subfolders plus a manifest.
"""
import argparse
import hashlib
import json
import wave
from pathlib import Path
import numpy as np

RATE = 16000
WIN = 19200  # 1.2s @ 16 kHz
CMD_LABELS = ("bat_den", "tat_den", "bat_cong_tac", "tat_cong_tac")


def read_wav_i16(path: Path) -> np.ndarray:
    with wave.open(str(path), "rb") as w:
        if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (RATE, 1, 2):
            raise ValueError(f"Expected 16kHz mono PCM16: {path}")
        return np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(np.float64)


def write_wav_i16(path: Path, samples: np.ndarray) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    pcm = np.clip(np.round(samples), -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(pcm.tobytes())


def detect_speech_bounds(x: np.ndarray):
    """Return (first_sample, last_sample, quiet_left_chunk, quiet_right_chunk)."""
    step = 480  # 30ms
    n = len(x) // step
    if n < 3:
        return 0, len(x), x[:min(len(x), step)], x[max(0, len(x) - step):]
    rms = np.array([np.sqrt(np.mean(x[k * step:(k + 1) * step] ** 2)) for k in range(n)])
    mx = float(np.max(rms))
    fl = float(np.percentile(rms, 15))
    th = max(fl * 1.8 + 15.0, fl + (mx - fl) * 0.14)
    act = np.where(rms >= th)[0]
    if len(act) == 0:
        first_s, last_s = 0, len(x)
    else:
        first_s = max(0, int(act[0]) * step)
        last_s = min(len(x), (int(act[-1]) + 1) * step)

    # Pick quietest 60ms chunk near left & right margins for seamless edge fill
    q_step = 960
    qn = len(x) // q_step
    if qn >= 2:
        qrms = np.array([np.sqrt(np.mean(x[k * q_step:(k + 1) * q_step] ** 2)) for k in range(qn)])
        q_left_idx = int(np.argmin(qrms[:max(1, qn // 2)]))
        q_right_idx = int(qn // 2 + np.argmin(qrms[qn // 2:]))
        q_left = x[q_left_idx * q_step:(q_left_idx + 1) * q_step]
        q_right = x[q_right_idx * q_step:(q_right_idx + 1) * q_step]
    else:
        q_left = x[:min(len(x), q_step)]
        q_right = x[max(0, len(x) - q_step):]
    return first_s, last_s, q_left, q_right


def tile_mirror(bg: np.ndarray, length: int) -> np.ndarray:
    """Seamlessly tile a quiet background snippet using alternating mirror polarity (no clicks)."""
    if length <= 0:
        return np.zeros(0, dtype=np.float64)
    if len(bg) == 0:
        return np.zeros(length, dtype=np.float64)
    out = np.empty(length, dtype=np.float64)
    pos = 0
    block = 0
    blen = len(bg)
    while pos < length:
        take = min(blen, length - pos)
        src = bg[::-1] if (block & 1) else bg
        out[pos:pos + take] = src[:take]
        pos += take
        block += 1
    return out


def wsola_time_stretch(x: np.ndarray, speed: float) -> np.ndarray:
    """Pitch-preserving WSOLA time-stretch. speed > 1.0 makes speech faster (shorter)."""
    if abs(speed - 1.0) < 1e-3 or len(x) < 800:
        return x.copy()
    win_len = 400      # 25ms frame (covers >2 pitch periods of male/female voice)
    hop_out = 160      # 10ms output hop (60% overlap)
    search_rad = 80    # +/-5ms cross-correlation alignment radius
    window = np.hanning(win_len)
    ov = win_len - hop_out  # 240 samples overlap

    n_in = len(x)
    n_frames = max(1, int((n_in - win_len) / (hop_out * speed)))
    out_len = n_frames * hop_out + win_len
    out = np.zeros(out_len, dtype=np.float64)
    norm = np.zeros(out_len, dtype=np.float64)

    # First frame at 0
    out[:win_len] += x[:win_len] * window
    norm[:win_len] += window
    prev_src = 0

    for i in range(1, n_frames):
        nom_src = int(round(i * hop_out * speed))
        if nom_src + win_len >= n_in:
            break
        # Natural continuation template from previous source frame
        nat_start = prev_src + hop_out
        if nat_start + ov <= n_in:
            ref = x[nat_start:nat_start + ov]
            ref_norm = np.linalg.norm(ref) + 1e-9
            lo = max(0, nom_src - search_rad)
            hi = min(n_in - win_len, nom_src + search_rad)
            best_src = nom_src
            best_corr = -1e18
            # Stride 2 samples for fast, accurate pitch phase match
            for cand in range(lo, hi + 1, 2):
                seg = x[cand:cand + ov]
                corr = float(np.dot(ref, seg)) / (ref_norm * (np.linalg.norm(seg) + 1e-9))
                if corr > best_corr:
                    best_corr = corr
                    best_src = cand
        else:
            best_src = min(nom_src, n_in - win_len)

        s_out = i * hop_out
        out[s_out:s_out + win_len] += x[best_src:best_src + win_len] * window
        norm[s_out:s_out + win_len] += window
        prev_src = best_src

    return out / np.maximum(norm, 1e-6)


def place_in_1200ms(x: np.ndarray, shift_samples: int, q_left: np.ndarray, q_right: np.ndarray) -> np.ndarray:
    """Place waveform into exact 19200-sample (1.2s) frame with seamless own-margin fill."""
    # Start from natural center placement + requested shift
    base_offset = (WIN - len(x)) // 2 + shift_samples
    buf = np.empty(WIN, dtype=np.float64)

    # Fill left & right uncovered regions seamlessly using own quiet margins
    if base_offset > 0:
        buf[:base_offset] = tile_mirror(q_left, base_offset)
    src_start = max(0, -base_offset)
    dst_start = max(0, base_offset)
    copy_len = min(len(x) - src_start, WIN - dst_start)
    if copy_len > 0:
        buf[dst_start:dst_start + copy_len] = x[src_start:src_start + copy_len]
    end_pos = dst_start + max(0, copy_len)
    if end_pos < WIN:
        buf[end_pos:] = tile_mirror(q_right, WIN - end_pos)

    # Smooth 4ms (64-sample) crossfade at splice boundaries if margins were filled
    xf = 64
    if base_offset > xf and base_offset + xf < WIN:
        alpha = np.linspace(0.0, 1.0, xf)
        bg = tile_mirror(q_left, xf)
        buf[base_offset:base_offset + xf] = bg * (1.0 - alpha) + buf[base_offset:base_offset + xf] * alpha
    if end_pos > xf and end_pos < WIN - xf:
        alpha = np.linspace(1.0, 0.0, xf)
        bg = tile_mirror(q_right, xf)
        buf[end_pos - xf:end_pos] = buf[end_pos - xf:end_pos] * alpha + bg * (1.0 - alpha)

    return buf


def clamp_shift_safe(first_s: int, last_s: int, x_len: int, desired_shift: int, margin_ms: int = 45) -> int:
    """Ensure active speech [first_s, last_s] stays safely inside [margin, WIN - margin]."""
    margin = margin_ms * 16
    base = (WIN - x_len) // 2
    min_shift = margin - (base + first_s)
    max_shift = (WIN - margin) - (base + last_s)
    if min_shift > max_shift:
        return (min_shift + max_shift) // 2
    return int(np.clip(desired_shift, min_shift, max_shift))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--export",
        type=Path,
        default=Path(r"D:\PTIT\DATN_PTIT\Gateway_DATN\dataset_tools\control-export"),
    )
    parser.add_argument(
        "--out",
        type=Path,
        default=Path(r"D:\PTIT\DATN_PTIT\Gateway_DATN\dataset_tools\control_aug_v5"),
    )
    parser.add_argument("--seed", type=int, default=2026)
    args = parser.parse_args()

    info = json.loads((args.export / "info.labels").read_text(encoding="utf8"))["files"]
    rng = np.random.default_rng(args.seed)

    # Clear old output if regenerating
    if args.out.exists():
        for p in args.out.rglob("*.wav"):
            p.unlink()

    stats = {}
    manifest_files = []
    seen = set()

    for idx, item in enumerate(sorted(info, key=lambda f: f["path"])):
        lbl = item["label"]["label"]
        src_path = args.export / item["path"]
        if not src_path.exists():
            continue
        x = read_wav_i16(src_path)
        digest = hashlib.sha256(x.tobytes()).digest()
        if digest in seen:
            continue
        seen.add(digest)

        first_s, last_s, q_left, q_right = detect_speech_bounds(x)
        speech_ms = (last_s - first_s) / 16.0

        if lbl in CMD_LABELS:
            # Variant 1: Pure Time-Shift (+/- 95..165ms, alternating left/right)
            direction = -1 if (idx % 2 == 0) else 1
            mag_ms = int(rng.integers(95, 166))
            sh1 = clamp_shift_safe(first_s, last_s, len(x), direction * mag_ms * 16)
            wav_shift = place_in_1200ms(x, sh1, q_left, q_right)
            tag_dir = f"sh{'L' if sh1 < 0 else 'R'}{abs(sh1) // 16:03d}"
            out1 = args.out / lbl / f"{lbl}.aug_{tag_dir}_{idx:04d}.wav"
            write_wav_i16(out1, wav_shift)
            stats[lbl] = stats.get(lbl, 0) + 1
            manifest_files.append({
                "path": f"{lbl}/{out1.name}",
                "category": "training",
                "label": {"type": "label", "label": lbl},
            })

            # Variant 2: Pitch-preserving WSOLA Fast Speech (1.15x - 1.32x) + gentle shift (+/-50..110ms)
            # If the clip is already very fast (< 340ms active), gently slow down (0.86x - 0.92x) instead
            if speech_ms < 340.0:
                spd = float(rng.uniform(0.86, 0.92))
            else:
                spd = float(rng.uniform(1.15, 1.32))
            xs = wsola_time_stretch(x, spd)
            fs2, ls2, ql2, qr2 = detect_speech_bounds(xs)
            sh2_dir = -direction  # Opposite direction to Variant 1 for broader coverage
            sh2_ms = int(rng.integers(45, 115))
            sh2 = clamp_shift_safe(fs2, ls2, len(xs), sh2_dir * sh2_ms * 16)
            wav_spd = place_in_1200ms(xs, sh2, ql2, qr2)
            out2 = args.out / lbl / f"{lbl}.aug_spd{int(round(spd * 100))}_{idx:04d}.wav"
            write_wav_i16(out2, wav_spd)
            stats[lbl] = stats.get(lbl, 0) + 1
            manifest_files.append({
                "path": f"{lbl}/{out2.name}",
                "category": "training",
                "label": {"type": "label", "label": lbl},
            })

        elif lbl == "unknown" and len(x) <= int(1.35 * RATE):
            # Keep class balance: 1 shifted or speed-adjusted copy for short unknown utterances
            if idx % 2 == 0:
                direction = -1 if ((idx // 2) % 2 == 0) else 1
                sh = clamp_shift_safe(first_s, last_s, len(x), direction * int(rng.integers(80, 150)) * 16)
                wav_u = place_in_1200ms(x, sh, q_left, q_right)
                tag = f"sh{'L' if sh < 0 else 'R'}{abs(sh) // 16:03d}"
            else:
                spd = float(rng.uniform(1.15, 1.30))
                xs = wsola_time_stretch(x, spd)
                fs2, ls2, ql2, qr2 = detect_speech_bounds(xs)
                sh = clamp_shift_safe(fs2, ls2, len(xs), int(rng.integers(-90, 91)) * 16)
                wav_u = place_in_1200ms(xs, sh, ql2, qr2)
                tag = f"spd{int(round(spd * 100))}"
            out_u = args.out / "unknown" / f"unknown.aug_{tag}_{idx:04d}.wav"
            write_wav_i16(out_u, wav_u)
            stats["unknown"] = stats.get("unknown", 0) + 1
            manifest_files.append({
                "path": f"unknown/{out_u.name}",
                "category": "training",
                "label": {"type": "label", "label": "unknown"},
            })

    (args.out / "info.labels").write_text(
        json.dumps({"version": 1, "files": manifest_files}, indent=2),
        encoding="utf8",
    )

    print(f"Generated {len(manifest_files)} clean augmented WAVs in: {args.out}")
    for k, v in sorted(stats.items()):
        print(f"  {k:14s}: +{v} clips ({v * 1.2:.1f}s)")


if __name__ == "__main__":
    main()
