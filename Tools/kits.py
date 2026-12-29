"""Portable Blueprint packages. The loaded assets need neither Python nor DockKit."""
from __future__ import annotations

import csv
import hashlib
import json
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SAMPLES = ROOT / "Examples"
KIT = {
    "PortEcho": ("BP_PortEchoDoor", "PE", ("Open", "Closed", "Leak", "Sealed")),
    "ShadeWatch": ("BP_ShadeWatchPost", "SW", ("Lit", "Dark", "Cover", "Crouch", "Wall", "Turn")),
}
FRAMES = {"PortEcho": ("PE_Open", "PE_Sealed"), "ShadeWatch": ("SW_Cover", "SW_Crouch")}
COLORS = ("Accent", "Cover", "Deck", "Guard", "Rim", "Wall")


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def package(path):
    buf = path.read_bytes()
    require(len(buf) > 2000 and buf[:4] == bytes.fromhex("c1832a9e"), "Invalid UE package " + path.name)
    require(b"/Script/DockKit" not in buf and b"/Script/HushDock" not in buf, "Authoring/game dependency " + path.name)
    return buf


def verify_sample(mod):
    sample, prefix, cases = KIT[mod]
    folder = SAMPLES / "Content/HushExamples"
    bp = package(folder / (sample + ".uasset"))
    require(("/Script/" + mod).encode() in bp and b"/Engine/BasicShapes/Cube" in bp, "Sample dependencies " + mod)
    for other in KIT.keys() - {mod}:
        require(("/Script/" + other).encode() not in bp, "Cross-plugin dependency " + sample)
    report = SAMPLES / "Reports" / (mod + ".csv")
    with report.open(encoding="utf-8-sig", newline="") as f:
        rows = list(csv.DictReader(f))
    require([r["level"] for r in rows] == [prefix + "_" + case for case in cases], "Map tests " + mod)
    for row, kind in zip(rows, cases):
        data = package(folder / "Maps" / (row["level"] + ".umap"))
        require(("/Game/HushExamples/" + sample).encode() in data, row["level"] + " missing BP")
        require(hashlib.sha256(bp).hexdigest() == row["bp_sha256"], "Stale Blueprint " + sample)
        require(hashlib.sha256(data).hexdigest() == row["level_sha256"], "Stale map " + row["level"])
        if mod == "PortEcho":
            db = {"Open": 34, "Leak": 4}.get(kind)
            require(int(row["events"]) == int(db is not None), "Incorrect hearing event " + kind)
            if db is not None:
                require(float(row["received_db"]) == db and float(row["investigate_x"]) == 85, "Delivered clue " + kind)
            else:
                require(not row["received_db"] and not row["investigate_x"], "Unheard clue " + kind)
        else:
            fraction = {"Wall": 0, "Crouch": 0, "Cover": .52}.get(kind, 1)
            detected = kind in ("Lit", "Turn", "Cover")
            require(abs(float(row["visible"]) - fraction) < .0001 and (float(row["evidence"]) > .12) == detected,
                    "Visible portion " + kind)
            require(int(row["detections"]) == int(detected) and bool(row["lost_frame"]) == (kind == "Turn"),
                    "Unexpected transition " + kind)
            if kind == "Turn":
                require(85 <= int(row["lost_frame"])-int(row["detection_frame"]) <= 97, "Incorrect release timing")
    for tint in COLORS:
        package(folder / f"Maps/{prefix}/MI_{prefix}_{tint}.uasset")
    print("PASS ", mod, sample, len(rows), "standalone maps including runtime events and hashes")


def sample_entries(mod):
    verify_sample(mod)
    sample, prefix, cases = KIT[mod]
    content = "Content/HushExamples/"
    files = [mod + ".md", f"Reports/{mod}.csv", content + sample + ".uasset"]
    files += [f"Frames/{frame}.png" for frame in FRAMES[mod]]
    files += [f"{content}Maps/{prefix}_{case}.umap" for case in cases]
    files += [f"{content}Maps/{prefix}/MI_{prefix}_{tint}.uasset" for tint in COLORS]
    return [(SAMPLES / rel, rel) for rel in files]


def starter_entries(mod, installed, assets):
    # Emit a content-only host, with the installed plugin's real editor DLL and link inputs.
    # The paths are the same whether opening this host or copying just the Content directory.
    descriptor = {"FileVersion": 3, "EngineAssociation": "5.9", "Category": "Samples",
                  "Plugins": [{"Name": mod, "Enabled": True}]}
    default = "PE_Open" if mod == "PortEcho" else "SW_Cover"
    game = ("[/Script/UnrealEd.ProjectPackagingSettings]\n"
            '+DirectoriesToAlwaysCook=(Path="/Game/HushExamples")\n')
    engine = ("[/Script/EngineSettings.GameMapsSettings]\n"
              f"GameDefaultMap=/Game/HushExamples/Maps/{default}\n"
              f"EditorStartupMap=/Game/HushExamples/Maps/{default}\n\n"
              "[/Script/WindowsTargetPlatform.WindowsTargetSettings]\n"
              "DefaultGraphicsRHI=DefaultGraphicsRHI_DX11\n")
    name = mod + "/"
    yield (json.dumps(descriptor, indent=4) + "\n").encode(), name + "Try" + mod + ".uproject"
    yield engine.encode(), name + "Config/DefaultEngine.ini"
    yield game.encode(), name + "Config/DefaultGame.ini"
    yield ROOT / "Config/DefaultInput.ini", name + "Config/DefaultInput.ini"
    for source, path in assets:
        yield source, name + path
    with zipfile.ZipFile(installed) as plugin:
        readme = False
        for info in plugin.infolist():
            if info.is_dir():
                continue
            relative = info.filename.replace("\\", "/")
            require(relative.startswith(mod + "/"), "Unexpected plugin content " + relative)
            data = plugin.read(info)
            if relative == f"{mod}/{mod}.uplugin":
                cfg = json.loads(data.decode("utf-8-sig"))
                require(cfg.get("Installed") and cfg.get("EnabledByDefault") is False, "Invalid installed plugin")
            if relative.startswith(mod + "/Source/") or relative == mod + "/README.md":
                require(data == (ROOT / "Plugins" / relative).read_bytes(), "Rebuild installed plugin " + relative)
            if relative == mod + "/README.md":
                readme = True
            yield data, name + "Plugins/" + relative
        require(readme, "Missing plugin guide")
