"""Offline integrity tests. Uses Python 3.10+ standard library and no network."""
from __future__ import annotations
import argparse
import csv
from html.parser import HTMLParser
import json
import math
from pathlib import Path
import re
import struct
import sys
from urllib.parse import unquote, urlparse
import wave
import zlib

ROOT = Path(__file__).resolve().parents[1]
DOC = ROOT / "Docs"
DATA = DOC / "Measured"
sys.path.insert(0, str(ROOT / "Tools"))
from kits import KIT, FRAMES, verify_sample
from repeat import summarize


def check(ok, note):
    if not ok:
        raise ValueError(note)


def rows(name):
    with (DATA / (name + ".csv")).open("r", encoding="utf-8-sig", newline="") as inp:
        return list(csv.DictReader(inp))


class Page(HTMLParser):
    def __init__(self):
        super().__init__()
        self.links = set()
        self.ids = set()

    def handle_starttag(self, tag, attrs):
        for attr, value in attrs:
            if attr in ("src", "poster", "href"):
                self.links.add(value)
            if attr == "id":
                check(value not in self.ids, "Duplicate id " + value)
                self.ids.add(value)


def local(base, target):
    link = urlparse(target)
    if link.scheme == "https":
        return
    check(not link.scheme and not link.netloc, "Unknown scheme " + target)
    path = (base.parent / unquote(link.path)).resolve()
    check(path == ROOT or ROOT in path.parents, "Escaping path " + target)
    check(path.exists(), str(base.name) + " refers to a missing file " + target)


def verify_page():
    page = Page()
    page.feed((DOC / "index.html").read_text(encoding="utf-8"))
    for link in page.links:
        if link.startswith("#"):
            check(link[1:] in page.ids, "Broken section " + link)
        else:
            local(DOC / "index.html", link)
    script = (DOC / "dock.js").read_text(encoding="utf-8")
    ids = set(re.findall(r"\$\('([^']+)'\)", script))
    check(ids <= page.ids, f"Unknown element ids {ids - page.ids}")
    shots = set(re.findall(r"'((?:cover|door)_[a-z]+)'", script))
    check(len(shots) == 10, "Expected ten interactive conditions")
    for name in shots:
        local(DOC / "index.html", "Frames/" + name + ".png")
    for md in (ROOT / "README.md", *DOC.glob("*.md"), *ROOT.glob("Plugins/*/README.md"), *ROOT.glob("Examples/*.md")):
        for link in re.findall(r"\[[^\]]+\]\(([^)]+)\)", md.read_text(encoding="utf-8")):
            local(md, link)
    print("PASS  offline references,", len(ids), "script targets and", len(shots), "comparison states")


def verify_png(path, dimensions=(1600,900)):
    raw = path.read_bytes()
    check(raw.startswith(b"\x89PNG\r\n\x1a\n"), path.name + " signature")
    pos, seen = 8, set()
    while pos < len(raw):
        length = struct.unpack_from(">I", raw, pos)[0]
        tag = raw[pos+4:pos+8]
        chunk = raw[pos+4:pos+length+8]
        crc = struct.unpack_from(">I", raw, pos+length+8)[0]
        check(zlib.crc32(chunk) == crc, path.name + " PNG checksum")
        seen.add(tag)
        if tag == b"IHDR":
            w, h = struct.unpack_from(">II", chunk, 4)
            check((w,h) == dimensions, path.name + " dimensions")
        pos += length+12
    check({b"IHDR", b"IDAT", b"IEND"} <= seen, path.name + " incomplete")


def verify_content(packaged):
    uproject = json.loads((ROOT / "HushDock.uproject").read_text(encoding="utf-8-sig"))
    check(uproject["EngineAssociation"] == "5.9", "Unexpected engine version")
    for module in ("PortEcho", "ShadeWatch"):
        mod = ROOT / "Plugins" / module
        cfg = json.loads((mod / (module + ".uplugin")).read_text(encoding="utf-8-sig"))
        check(cfg["Modules"][0]["Type"] == "Runtime" and not cfg.get("CanContainContent"), module)
        check(cfg.get("EnabledByDefault") is False, module + " needs an explicit project activation")
        cs = (mod / "Source" / module / (module + ".Build.cs")).read_text(encoding="utf-8")
        check(set(re.findall(r'"(\w+)"', cs)) == {"Core", "CoreUObject", "Engine"}, "Plugin dependencies changed")
        check(any(p["Name"] == module and p["Enabled"] for p in uproject["Plugins"]), module)
    for n in ("M_HD_Alloy", "M_HD_Glass", "M_HD_Signal"):
        check((ROOT / "Content/HushDock" / (n+".uasset")).stat().st_size > 2000, n)
    print("PASS  independent runtime module descriptors and game materials")
    result = json.loads((DATA / "results.json").read_text(encoding="utf-8"))
    js = (DATA / "results.js").read_text(encoding="utf-8").strip()
    check(json.loads(js.removeprefix("window.HUSH_RESULTS = ").removesuffix(";")) == result, "Page data mismatch")
    if packaged:
        check(result["profile"] == "Win64 Development", "Run collect.py using packaged results")
    for file, field, name, want, minimum in (
        ("checks", "checks", "pass", "1", 81), ("mission", "missions", "pass", "1", 31),
        ("controls", "controls", "ok", "1", 17), ("automation", "editor", "state", "Success", 4)):
        numbers = rows(file)
        check(len(numbers) == result[field] >= minimum and all(row[name] == want for row in numbers), file)
        keys = [next(iter(row.values())) for row in numbers]
        check(len(set(keys)) == len(keys), "Duplicate row in " + file)
    ref = rows("reference")[0]
    check(int(ref["cases"]) >= 400 and int(ref["mismatches"]) == 0 and float(ref["max_db_error"]) < 1e-4,
          "Route reference error")
    runs = rows("extraction")
    check({int(r["fps"]) for r in runs} == {30, 60, 120} and
          all(r["intel"] == r["clear"] == r["success"] == "1" and r["events"] == "0" for r in runs),
          "Extraction failed")
    strides = rows("strides")
    check(len(strides) == 9 and result["strides"] == strides, "Gait trials")
    for mode, rate, step in (("walk", 287, 114), ("run", 486, 160), ("crouch", 143, 66)):
        group = [r for r in strides if r["mode"] == mode]
        check({int(r["fps"]) for r in group} == {30, 60, 120}, "Missing " + mode + " cadence")
        expected = rate * 2 // step
        for trial in group:
            check(int(trial["steps"]) == expected and abs(float(trial["last_cm"])-expected*step) < .01 and
                  abs(float(trial["travel_cm"])-rate*2) < .01 and trial["ok"] == "1", "Bad gait " + mode)
    ticks = rows("timings")
    check(ticks == result["timings"] and len(ticks) >= 10, "Benchmarks inconsistent")
    for r in ticks:
        check(0 < float(r["p50_us"]) <= float(r["p95_us"]) <= float(r["p99_us"]) and
              math.isfinite(float(r["checksum"])), "Invalid timing row " + r["operation"])
    print("PASS  measured results", result["profile"], "/", len(runs), "successful continuous mission routes")
    shots = rows("shots")
    check(len(shots) == len(result["frames"]) == 13, "Missing screenshot record")
    for r in shots:
        check(result["frames"][r["name"]] == r, r["name"]+" record")
        verify_png(DOC / "Frames" / (r["name"]+".png"))
    movie = DOC / "HushDock.mp4"
    check(movie.stat().st_size > 1_000_000 and movie.read_bytes()[4:8] == b"ftyp", "Bad movie container")
    clip = DATA / "mixer-ab.wav"
    if clip.is_file():
        with wave.open(str(clip), "rb") as fp:
            rate = fp.getframerate()
            check(fp.getnchannels() == 2 and fp.getsampwidth() == 2 and
                  abs(fp.getnframes()/rate - 4.1) < .001, "WAV format")
            signals = [fp.readframes(round(rate*.82)) for _ in range(5)]
            check(not any(signals[3]) and all(any(signals[i]) for i in (0,1,2,4)), "Expected one silent window")
        print("PASS  5 locally generated stereo windows")
    else:
        print("SKIP  optional local mixer-ab.wav")
    op, leak, direct, seal, detour = rows("mixer")
    check(float(leak["high_band_fraction"]) < .3*float(op["high_band_fraction"]) and
          float(seal["peak"]) == 0 and float(detour["peak"]) > 0, "Mixer reference")
    print("PASS  13 PNG files with valid chunks, MP4 container, 5 measured mixer rows")



def verify_additional():
    for name in ("mission", "door_detour", "cover_lit"):
        verify_png(DOC/"Preview"/(name+".png"))
    shots = {r["name"] for r in rows("shots")}
    for group, size in (("render-checks", 34), ("es31-checks", 18)):
        info = rows(group)
        keys = {(r["test"], r["quantity"]) for r in info}
        check(len(info) == len(keys) == size, group+" incomplete or duplicate")
        for r in info:
            check(float(r["min"]) <= float(r["observed"]) <= float(r["max"]), group+" "+r["test"])
        check({k for k, q in keys if q == "rgb_std"} == shots, group+" screenshot coverage")
        check({k for k, q in keys if q == "difference"} ==
              {"door_panels", "corridor_route", "direct_control", "change_posture", "light_switch"}, group)
        if group == "render-checks":
            check({k for k, q in keys if q == "editor_mae"} == shots and
                  {k for k, q in keys if q == "title_IoU"} == {"mission","door_open","cover_lit"}, group)
    print("PASS  recorded 34 desktop and 18 ES3.1 preview checks")
    startup = rows("startup")
    check([r["project"] for r in startup] == ["Control", "Control-en", "HushDock"] and
          startup[0]["condition_failures_before_engine_init"] == startup[2]["condition_failures_before_engine_init"] and
          all(r["other_errors"] == "0" for r in startup), "Check engine and project startup logs")
    repeated = json.loads((DATA/"repeat.json").read_text(encoding="utf-8-sig"))
    result, pairs = summarize(rows("repeat"), repeated["trials"])
    check(repeated["comparisons"] == pairs, "Stale timing comparisons")
    summary = [{k: str(v) for k, v in r.items()} for r in result]
    check(rows("repeat-summary") == summary, "Stale timing summary")
    game = json.loads((DATA/"windows-archive.json").read_text(encoding="utf-8-sig"))
    check(re.fullmatch("[a-f0-9]{64}", game["sha256"]) and game["sha256"] == repeated["archive_sha256"],
          "Windows archive not linked to repetition trials")
    check([game[n] for n in ("checks", "levels", "controls", "shots")] ==
          [len(rows(n)) for n in ("checks","mission","controls","shots")] and
          game["resolution"] == "1440x810", "Windows archive measurements")
    print("PASS ", repeated["trials"], "launches, 10 workloads, 3 paired comparisons, Windows record")


def verify_kits():
    examples = ROOT/"Examples"
    for mod in KIT:
        verify_sample(mod)
        for name in FRAMES[mod]:
            verify_png(examples/"Frames"/(name+".png"), (1280,720))
        def cases(label):
            with (examples/"Reports"/(label+".csv")).open(encoding="utf-8-sig",newline="") as f:
                return list(csv.DictReader(f))
        reference = cases(mod)
        archive = mod+"-Ready-UE5.9-Win64.zip"
        hashes = set()
        for mode in ("Editor", "Win64"):
            label = mod+"-"+mode
            proof = json.loads((examples/"Reports"/(label+".json")).read_text(encoding="utf-8-sig"))
            check(proof["archive"] == archive and proof["module"] == mod and proof["mode"] == mode and
                  proof["maps"] == len(reference) and re.fullmatch("[a-f0-9]{64}",proof["sha256"]), label)
            hashes.add(proof["sha256"])
            actual = cases(label)
            check(len(actual) == len(reference), label+" count")
            for original, run in zip(reference, actual):
                for key, value in original.items():
                    if key in ("detection_frame","lost_frame") and value:
                        check(abs(int(value)-int(run[key])) <= 6, label+" transition timing")
                    elif key in ("evidence","visible","received_db","investigate_x") and value:
                        check(abs(float(run[key])-float(value)) < 0.0001, label+" "+key)
                    else:
                        check(run[key] == value, label+" "+key+" "+original["level"])
        check(len(hashes) == 1, mod+" editor and packaged tests must use the same archive")
        print("PASS ", mod, "verified editor and cooked readings from the same Ready archive")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--allow-editor", action="store_true")
    args = parser.parse_args()
    verify_content(not args.allow_editor)
    verify_page()
    verify_additional()
    verify_kits()
