"""Read actual Print String output from a UE -game process, with no game or test DLL."""
import argparse
import csv
import hashlib
from pathlib import Path
import re


DOORS = {"PE_Open": (1, 34), "PE_Closed": (0, None), "PE_Leak": (1, 4), "PE_Sealed": (0, None)}
SIGHT = {"SW_Lit": (1, True), "SW_Dark": (1, False), "SW_Cover": (.52, True),
         "SW_Crouch": (0, False), "SW_Wall": (0, False), "SW_Turn": (1, True)}
DECIMAL = r"(-?\d+(?:\.\d+)?)"


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def single(expression, text):
    values = re.findall(expression, text)
    require(len(values) == 1, f"Expected one match for {expression}, got {values}")
    return values[0]


def validate(root, level):
    log = (root / (level + ".log")).read_text(encoding="utf-8-sig", errors="replace")
    for bad in ("Ensure condition failed", "Fatal error:", ": Error:", "LogBlueprint: Error:", "LogBlueprint: Warning:",
                "LogScript: Warning:", "LogLinker: Warning:", "LogStreaming: Error:",
                "Failed to load '/Script/DockKit'", "Failed to load '/Script/HushDock'"):
        require(bad not in log, f"Inspect {level} for {bad}")
    require("LogExit: Exiting." in log, "Engine did not finish normally")
    bp = "BP_PortEchoDoor" if level in DOORS else "BP_ShadeWatchPost"
    lines = [s for s in log.splitlines() if "LogBlueprintUserMessages:" in s and bp in s]
    require(lines, "No BP execution for " + bp)
    text = "\n".join(lines)
    values = dict(level=level, events="", received_db="", investigate_x="", visible="", evidence="", detections="", lost_frame="",
                  detection_frame="", bp_sha256=digest(root / "Content/HushExamples" / (bp + ".uasset")),
                  level_sha256=digest(root / "Content/HushExamples/Maps" / (level + ".umap")))
    if level in DOORS:
        expected, db = DOORS[level]
        count = int(single(r"PortEcho listeners = (\d+)", text))
        hits = re.findall(r"PortEcho received dB = " + DECIMAL, text)
        require(count == len(hits) == expected, f"Unexpected dispatch in {level} {hits}, count {count}")
        values["events"] = count
        if db is not None:
            require(abs(float(hits[0]) - db) < .01, f"Wrong attenuation {hits[0]}")
            values["received_db"] = float(hits[0])
            goal = single("investigate = X=" + DECIMAL + " Y=" + DECIMAL + " Z=" + DECIMAL, text)
            require(all(abs(float(v)-ref) < .01 for v, ref in zip(goal, (85, 0, 120))), f"Unexpected goal {goal}")
            values["investigate_x"] = float(goal[0])
    else:
        visible, evidence = (float(x) for x in single(
            r"ShadeWatch visible = " + DECIMAL + r"\s+evidence = " + DECIMAL, text))
        fraction, expected_detection = SIGHT[level]
        hits = [s for s in lines if "ShadeWatch detected" in s]
        require(abs(visible - fraction) < .001, f"{level} wrong exposure {visible}")
        require(0 <= evidence <= 1 and (evidence > .12) == expected_detection,
                f"{level} unexpected evidence {evidence}")
        lost = [s for s in lines if "ShadeWatch lost" in s]
        require(len(hits) == int(expected_detection) and len(lost) == int(level == "SW_Turn"), "Incorrect change events")
        values.update(visible=visible, evidence=evidence, detections=len(hits))
        if hits:
            frame = int(single(r"\[\s*(\d+)\]LogBlueprintUserMessages:", hits[0]))
            require(10 <= frame < 360, f"Event fired too early or too late at frame {frame}")
            values["detection_frame"] = frame
            if lost:
                dropped = int(single(r"\[\s*(\d+)\]LogBlueprintUserMessages:", lost[0]))
                require(85 <= dropped-frame <= 97, f"Unexpected release delay {dropped-frame}")
                values["lost_frame"] = dropped
    return values


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--root", type=Path, required=True)
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument("--level", choices=list(DOORS) + list(SIGHT))
    group.add_argument("--report", action="store_true")
    args = p.parse_args()
    if args.report:
        cases = DOORS if args.root.name == "PortEcho" else SIGHT
        readings = [validate(args.root, level) for level in cases]
        with (args.root / (args.root.name + ".csv")).open("w", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, fieldnames=list(readings[0]))
            w.writeheader()
            w.writerows(readings)
    else:
        validate(args.root, args.level)
        print("PASS", args.level)
