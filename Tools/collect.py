"""Collect only HushDock's own metrics and raw UE screenshots. No engine logs in the release."""
from __future__ import annotations

import argparse
import csv
import json
import re
import shutil
import struct
from pathlib import Path

from check_mixer import evaluate
from report import build

ROOT = Path(__file__).resolve().parents[1]
SHOTS = ("mission", "door_open", "door_detour", "door_sealed", "door_baseline",
         "cover_lit", "cover_low", "cover_dark", "cover_baseline", "close", "harbor",
         "cover_clear", "door_leak")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read_log(file):
    raw = file.read_text(encoding="utf-8-sig", errors="replace")
    require("HUSH_DONE ok=1" in raw and "HUSH_FAIL" not in raw, "Incomplete " + file.name)
    for bad in ["Fatal error:", "Ensure condition failed:", "HUSH_ASSET Missing", "HUSH_INIT failed"]:
        require(bad not in raw, f"{file.name}: {bad}")
    return [s.split("HUSH_", 1)[-1].rstrip() for s in raw.splitlines()
            if "LogTemp: Display: HUSH_" in s]


def parse_pairs(line):
    return dict(re.findall(r"(\w+)=([^\s]+)", line))


def read_table(file):
    with file.open(encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def write_table(file, rows):
    with file.open("w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=rows[0].keys())
        w.writeheader()
        w.writerows(rows)


def collect(work: Path, packaged: bool, dest: Path):
    stem = "Pack" if packaged else ""
    base = work / ("Pack/Windows/HushDock" if packaged else "Lab") / "Saved/HushDock"
    data, frames = dest / "Measured", dest / "Frames"
    data.mkdir(exist_ok=True, parents=True)
    frames.mkdir(exist_ok=True, parents=True)
    test, shot, audio = (read_log(work / (stem + m + ".log")) for m in ("Test", "Shots", "Audio"))
    checks, mission, timings = (read_table(base / f) for f in ("checks.csv", "mission.csv", "timings.csv"))
    require(len(checks) >= 81 and len(mission) >= 31 and len(timings) >= 10, "Missing world tests")
    require(all(row["pass"] == "1" for row in checks + mission), "World test failed")
    keys = [dict(action=s.split()[1], **parse_pairs(s)) for s in test if s.startswith("KEY ")]
    require(len(keys) >= 17 and all(row["ok"] == "1" for row in keys), "Missing controller result")
    ref = [parse_pairs(s) for s in test if s.startswith("REFERENCE ")]
    require(len(ref) == 1 and ref[0]["mismatches"] == "0" and int(ref[0]["cases"]) >= 400,
            "Reference comparison missing or inconsistent")
    strides = [parse_pairs(s) for s in test if s.startswith("STRIDE ")]
    require({(r["mode"], int(r["fps"])) for r in strides} ==
            {(m, h) for m in ("walk", "run", "crouch") for h in (30, 60, 120)} and
            len(strides) == 9 and all(r["ok"] == "1" for r in strides), "Invalid gait runs")
    routes = [{k: v for k, v in parse_pairs(s).items() if k in
               ("fps", "clear", "success", "intel", "max_alert", "events", "time")}
              for s in test if s.startswith("MISSION ")]
    require({int(r["fps"]) for r in routes} == {30, 60, 120} and
            all(r["clear"] == r["intel"] == r["success"] == "1" for r in routes), "Route incomplete")
    auto = json.loads((work / "Automation/index.json").read_text(encoding="utf-8-sig"))
    tests = [dict(test=t["fullTestPath"], state=t["state"], errors=t["errors"], warnings=t["warnings"])
             for t in auto["tests"] if t["fullTestPath"].startswith("HushDock.")]
    require(len(tests) >= 4 and all(t["state"] == "Success" and not t["errors"] and not t["warnings"]
                                    for t in tests), "Editor test result missing or unsuccessful")
    photos = {s.split()[1]: parse_pairs(s) for s in shot if s.startswith("SHOT ")}
    require(set(photos) == set(SHOTS), "Unexpected list of measured game frames")
    require(photos["door_open"]["gate"] == "D07" and photos["door_detour"]["gate"] == "East" and
            photos["door_sealed"]["heard"] == "0" and photos["door_baseline"]["heard"] == "1" and
            photos["door_leak"]["gate"] == "D07", "Acoustic scenarios changed")
    lit, dark, crouch = (photos["cover_" + n] for n in ("lit", "dark", "low"))
    require(float(lit["visible"]) == float(dark["visible"]) == .52 and
            float(lit["evidence"]) > .115 > float(dark["evidence"]) and
            float(crouch["evidence"]) == 0, "Visual scenarios changed")
    for name in SHOTS:
        f = base / "Frames" / (name + ".png")
        with f.open("rb") as png:
            header = png.read(24)
        require(header[:8] == b"\x89PNG\r\n\x1a\n" and f.stat().st_size > 100_000, f"Invalid {name}")
        w, h = struct.unpack(">II", header[16:])
        require(w >= 1280 and 9*w == 16*h, f"Unexpected resolution {w} x {h}")
        shutil.copyfile(f, frames / f.name)

    # The sight control still scans the probes in the background. Store the active decision separately.
    photo_rows = [dict(name=n, **v, active_evidence="0.000" if n == "cover_baseline" else v["evidence"])
                  for n, v in photos.items()]
    mixer_inputs = [parse_pairs(s) for s in audio if s.startswith("AUDIO cue=")]
    require(len(mixer_inputs) == 5 and mixer_inputs[3]["proxy"] == "0", "Missing mixer routing results")
    mixer = evaluate(base / "PortEchoMixer.wav", data, True)
    for f in ("checks.csv", "mission.csv", "timings.csv"):
        shutil.copyfile(base / f, data / f)
    for name, table in (("controls", keys), ("reference", ref), ("extraction", routes), ("automation", tests),
                        ("shots", photo_rows), ("strides", strides), ("mixer-paths", mixer_inputs)):
        write_table(data / (name + ".csv"), table)
    report = dict(profile="Win64 Development" if packaged else "Editor -game", engine="UE 5.9.0",
                  checks=len(checks), missions=len(mission), controls=len(keys), editor=len(tests),
                  reference=ref[0], routes=routes, strides=strides, timings=timings, audio=mixer,
                  frames={r["name"]: r for r in photo_rows})
    js = json.dumps(report, ensure_ascii=False, indent=2)
    (data / "results.json").write_text(js + "\n", encoding="utf-8")
    (data / "results.js").write_text("window.HUSH_RESULTS = " + js + ";\n", encoding="utf-8")
    build(dest)
    print("Collected", report["profile"], len(checks), len(mission), len(keys), len(tests), "into", dest)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--editor", action="store_true", help="Read editor -game runs instead of packaged runs")
    p.add_argument("--dest", type=Path, default=ROOT / "Docs")
    args = p.parse_args()
    collect(args.work, not args.editor, args.dest)
