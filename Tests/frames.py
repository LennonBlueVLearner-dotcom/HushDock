"""Measure rendered gameplay changes without altering any screenshot. Needs NumPy and Pillow."""
from __future__ import annotations

import argparse
import csv
from pathlib import Path

import numpy as np
from PIL import Image


NAMES = ("mission", "door_open", "door_detour", "door_sealed", "door_baseline", "door_leak",
         "cover_lit", "cover_low", "cover_dark", "cover_baseline", "close", "harbor", "cover_clear")

# Regions are expressed on the 1600 x 900 reference canvas. All captures must be 16:9.
# Accept a visible state transition, not a particular color grading or raw frame hash.
REGIONS = [
    ("door_panels", "door_open", "door_detour", (783, 445, 817, 558), 24.0),
    ("corridor_route", "door_detour", "door_open", (698, 229, 911, 257), 5.0),
    ("direct_control", "door_sealed", "door_baseline", (460, 490, 1230, 530), 4.0),
    ("change_posture", "cover_lit", "cover_low", (286, 367, 397, 574), 15.0),
    ("light_switch", "cover_lit", "cover_dark", (85, 351, 554, 690), 20.0)
]


def read(folder, name, box=None):
    with Image.open(folder / (name+".png")) as image:
        if image.width*9 != image.height*16 or image.width < 960:
            raise ValueError("Unexpected resolution for " + name)
        arr = np.asarray(image, dtype=np.uint8)
        if box:
            x0, y0, x1, y1 = [round(n*image.width/1600) for n in box]
            arr = arr[y0:y1, x0:x1]
        return arr[:, :, :3].astype(np.int16)


def test(folder, reference=None, result=None):
    records = []
    for label, a, b, box, threshold in REGIONS:
        first, second = (read(folder, name, box) for name in (a, b))
        change = np.abs(first - second).mean()
        if label == "light_switch":
            change = first.mean() - second.mean()
        print(label, f"change={change:.3f} min={threshold}")
        if change < threshold:
            raise ValueError("Visible scene change missing: " + label)
        records.append({"test":label, "quantity":"difference", "observed":round(change,3), "min":threshold, "max":255})

    for name in NAMES:
        frame = read(folder, name)
        contrast = frame.std()
        if contrast < 20:
            raise ValueError("Blank or uniform image: " + name)
        records.append(dict(test=name,quantity="rgb_std",observed=round(contrast,3),min=20,max=128))
        if reference is not None:
            other = read(reference, name)
            if frame.shape != other.shape:
                raise ValueError("Use reference images with the same resolution")
            average = np.abs(frame - other).mean()
            if average > 12:
                raise ValueError(f"{name} differs from reference by {average:.3f} on average")
            records.append(dict(test=name,quantity="editor_mae",observed=round(average,4),min=0,max=12))
            if name in ("mission","door_open","cover_lit"):
                # Compare title text with the same Chinese label rendered in the editor.
                aa = frame[58:92,46:450].min(axis=2) > 150
                bb = other[58:92,46:450].min(axis=2) > 150
                overlap = float(np.sum(aa & bb))/max(1,int(np.sum(aa | bb)))
                print(name, f"title_IoU={overlap:.3f}")
                if overlap < .9:
                    raise ValueError("Title glyphs changed or missing: " + name)
                records.append(dict(test=name,quantity="title_IoU",observed=round(overlap,4),min=.9,max=1))
    if result:
        with result.open("w",encoding="utf-8",newline="") as f:
            w = csv.DictWriter(f,fieldnames=list(records[0]))
            w.writeheader()
            w.writerows(records)
    print("PASS",len(NAMES),"frames,",len(records),"numeric checks")


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--result", type=Path)
    args=parser.parse_args()
    test(args.folder,args.reference,args.result)
