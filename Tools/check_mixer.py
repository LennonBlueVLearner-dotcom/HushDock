"""Measure actual UE master output (48 kHz stereo PCM16). Requires NumPy."""
import argparse
import csv
import math
from pathlib import Path
import wave

import numpy as np

NAMES = ("open", "leak", "same_room_right", "sealed", "detour")
ROOT = Path(__file__).resolve().parents[1]


def db(value):
    return 10 * math.log10(max(float(value), 1e-12))


def evaluate(path, results, save_clip=False):
    with wave.open(str(path)) as wav:
        if wav.getnchannels() != 2 or wav.getsampwidth() != 2:
            raise ValueError("Expected a 2-channel PCM16 UE recording")
        rate = wav.getframerate()
        samples = np.frombuffer(wav.readframes(wav.getnframes()), dtype="<i2").reshape(-1, 2)
    data = samples.astype("float64") / 32768
    t = len(data) / rate
    if not 5.0 < t < 20:
        raise ValueError(f"Unexpected recording duration {t:.4f} s")
    rows = []
    windows = []
    for index, name in enumerate(NAMES):
        # Master capture: frame 30..435. Cues: 60, 135, 210, 285, 360.
        center = (30 + 75 * index) * t / 405
        a, b = round((center - .10) * rate), round((center + .72) * rate)
        stereo = data[a:b]
        power = np.mean(stereo ** 2, axis=0)
        fft = abs(np.fft.rfft(stereo, axis=0)) ** 2
        bins = np.fft.rfftfreq(len(stereo), 1 / rate)
        total = np.sum(fft)
        high = np.sum(fft[bins >= 3000])
        ratio = float(high / total) if total else 0
        peak = float(np.max(abs(stereo)))
        row = dict(cue=name, time_s=round(center, 4),
                   left_rms_dbfs=round(db(power[0]), 3),
                   right_rms_dbfs=round(db(power[1]), 3),
                   peak=round(peak, 7), high_band_fraction=round(ratio, 6))
        rows.append(row)
        windows.append((a, b))
        print(row)
    op, leak, right, mute, turn = rows
    checks = {
        "open_from_left": op["peak"] > .01 and op["left_rms_dbfs"] > op["right_rms_dbfs"] + 12,
        "door_leak": 0 < leak["peak"] < op["peak"] * .3,
        "filter_changes_spectrum": 0 < leak["high_band_fraction"] < op["high_band_fraction"] * .3,
        "same_room_from_right": right["peak"] > .01 and right["right_rms_dbfs"] > right["left_rms_dbfs"] + 12,
        "seal_silent": mute["peak"] < .0001,
        "different_entrance": turn["peak"] > .0001 and turn["right_rms_dbfs"] > -96 and
                              turn["right_rms_dbfs"] > op["right_rms_dbfs"] + 12,
        "no_clipping": np.max(np.abs(data)) < .99,
    }
    if results:
        results.mkdir(parents=True, exist_ok=True)
        with (results / "mixer.csv").open("w", encoding="utf-8", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=list(op))
            writer.writeheader()
            writer.writerows(rows)
        if save_clip:
            # No per-cue normalization. The comparisons preserve gain, silence and pan.
            trimmed = np.concatenate([samples[a:b] for a, b in windows])
            with wave.open(str(results / "mixer-ab.wav"), "wb") as out:
                out.setnchannels(2)
                out.setsampwidth(2)
                out.setframerate(rate)
                out.writeframes(trimmed.tobytes())
    for k, ok in checks.items():
        print(k, "PASS" if ok else "FAIL")
    if not all(checks.values()):
        raise SystemExit("Audio acceptance conditions not met")
    return rows


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("recording", type=Path)
    ap.add_argument("--results", type=Path)
    ap.add_argument("--clip", action="store_true")
    args = ap.parse_args()
    evaluate(args.recording, args.results, args.clip)
