"""Generate enclosure-acoustics (low-pass muffled + slight shift) augmented WAVs
focused on separating `tat_den` from `bat_den` inside a closed gateway enclosure.

Applies the SAME low-pass filter distribution (2.8 - 4.4 kHz) to BOTH `tat_den`
and `bat_den` so the CNN cannot cheat by equating "muffled = tat_den", forcing it
to learn the genuine phonetic/tonal contrast ('tắt' vs 'bật') even when high
frequencies (>3 kHz) of the unvoiced 't' plosive are attenuated by the enclosure.
"""
import argparse
import hashlib
import json
from pathlib import Path
import numpy as np
from scipy.signal import butter, sosfilt

from augment_control_v5 import (
    RATE,
    WIN,
    clamp_shift_safe,
    place_in_1200ms,
    read_wav_i16,
    write_wav_i16,
    wsola_time_stretch,
)


def detect_bounds_tail_safe(x: np.ndarray):
    """Conservative speech-bound detector that preserves quiet Vietnamese nasal tails ('-èn')."""
    step = 320  # 20ms
    n = len(x) // step
    if n < 4:
        return 0, len(x), x[:min(len(x), step)], x[max(0, len(x) - step):], 1.0, 1.0

    rms = np.array([np.sqrt(np.mean(x[k * step:(k + 1) * step] ** 2)) for k in range(n)])
    mx = float(np.max(rms))
    fl = float(np.percentile(rms, 15))

    # Sensitive threshold (6% of dynamic range) so quiet '-èn' tail is NOT missed
    th = max(fl * 1.5 + 12.0, fl + (mx - fl) * 0.06)
    act = np.where(rms >= th)[0]
    if len(act) == 0:
        first_s, last_s = 0, len(x)
    else:
        # Add 40ms head guard and 80ms tail guard around detected activity
        first_s = max(0, int(act[0]) * step - 640)
        last_s = min(len(x), (int(act[-1]) + 1) * step + 1280)

    head_ratio = float(np.max(rms[:2])) / max(mx, 1e-6)
    tail_ratio = float(np.max(rms[-3:])) / max(mx, 1e-6)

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
    return first_s, last_s, q_left, q_right, head_ratio, tail_ratio


def is_complete_source_clip(x: np.ndarray) -> bool:
    """Reject source clips that were already head- or tail-truncated in control-export."""
    step = 320  # 20ms
    n = len(x) // step
    if n < 10:
        return False
    rms = np.array([np.sqrt(np.mean(x[k * step:(k + 1) * step] ** 2)) for k in range(n)])
    mx = float(np.max(rms))
    if mx < 120.0:
        return False
    fl = float(np.percentile(rms, 15))
    dyn = max(mx - fl, 1.0)
    # First 40ms and last 60ms must be settled near the clip's own noise floor (<12% dynamic range)
    if (float(np.max(rms[:2])) - fl) / dyn > 0.12:
        return False
    if (float(np.max(rms[-3:])) - fl) / dyn > 0.12:
        return False
    return True


def apply_enclosure_lpf(x: np.ndarray, cutoff_hz: int) -> np.ndarray:
    """2nd-order Butterworth low-pass simulating closed enclosure high-frequency roll-off."""
    x_dc = x - np.mean(x)
    sos = butter(2, cutoff_hz, fs=RATE, btype="low", output="sos")
    return sosfilt(sos, x_dc)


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
        default=Path(r"D:\PTIT\DATN_PTIT\Gateway_DATN\dataset_tools\control_box_tat_den"),
    )
    parser.add_argument("--seed", type=int, default=2026)
    parser.add_argument(
        "--only-tat-den",
        action="store_true",
        help="Only generate tat_den clips (skip paired bat_den anti-shortcut clips).",
    )
    args = parser.parse_args()

    info = json.loads((args.export / "info.labels").read_text(encoding="utf8"))["files"]
    rng = np.random.default_rng(args.seed)

    if args.out.exists():
        for p in args.out.rglob("*.wav"):
            p.unlink()

    manifest = []
    seen = set()
    counts = {"tat_den": 0, "bat_den": 0}
    skipped_truncated = {"tat_den": 0, "bat_den": 0}
    tail_hot_out = 0

    for idx, item in enumerate(sorted(info, key=lambda f: f["path"])):
        lbl = item["label"]["label"]
        if lbl not in ("tat_den", "bat_den"):
            continue
        if args.only_tat_den and lbl == "bat_den":
            continue
        src_path = args.export / item["path"]
        if not src_path.exists():
            continue
        x = read_wav_i16(src_path)
        h = hashlib.sha256(x.tobytes()).digest()
        if h in seen:
            continue
        seen.add(h)

        # Skip source clips that already have truncated head or tail in control-export
        if not is_complete_source_clip(x):
            skipped_truncated[lbl] += 1
            continue

        # Generate 1 enclosure-LPF + shift variant for EVERY clean tat_den,
        # and for EVERY 2nd clean bat_den so both classes share the exact same
        # LPF distribution (prevents CNN from learning "muffled = tat_den").
        if lbl == "bat_den" and (idx % 2 != 0):
            continue

        cutoff = int(rng.integers(2800, 4401))
        xl = apply_enclosure_lpf(x, cutoff)

        # Every 3rd clip also applies gentle natural speed variation (1.06x - 1.18x)
        if idx % 3 == 0:
            spd = float(rng.uniform(1.06, 1.18))
            xl = wsola_time_stretch(xl, spd)
            tag_spd = f"_s{int(round(spd * 100))}"
        else:
            tag_spd = ""

        fs, ls, ql, qr, _, _ = detect_bounds_tail_safe(xl)
        sh_dir = -1 if (idx % 2 == 0) else 1
        sh_ms = int(rng.integers(40, 105))
        # Strict 75ms margin on both sides so '-èn' tail is NEVER clipped
        sh = clamp_shift_safe(fs, ls, len(xl), sh_dir * sh_ms * 16, margin_ms=75)
        wav_out = place_in_1200ms(xl, sh, ql, qr)

        # Prevent clipping while keeping natural mic level
        pk = float(np.max(np.abs(wav_out)))
        if pk > 30000.0:
            wav_out *= 30000.0 / pk

        # Final post-check: verify output tail is genuinely settled
        if not is_complete_source_clip(wav_out):
            tail_hot_out += 1
            continue

        out_path = args.out / lbl / f"{lbl}.box_lp{cutoff}{tag_spd}_{idx:04d}.wav"
        write_wav_i16(out_path, wav_out)
        counts[lbl] += 1
        manifest.append({
            "path": f"{lbl}/{out_path.name}",
            "category": "training",
            "label": {"type": "label", "label": lbl},
        })

    (args.out / "info.labels").write_text(
        json.dumps({"version": 1, "files": manifest}, indent=2),
        encoding="utf8",
    )
    print(f"Generated {len(manifest)} clean enclosure-acoustics WAVs in: {args.out}")
    for k, v in counts.items():
        print(f"  {k:10s}: +{v} clips ({v * 1.2:.1f}s) | skipped truncated src: {skipped_truncated[k]}")
    print(f"  post-check rejected: {tail_hot_out}")


if __name__ == "__main__":
    main()
