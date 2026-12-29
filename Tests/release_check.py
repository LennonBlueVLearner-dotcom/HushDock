"""Validate every shipped file, compare source bytes and optionally stage the two playable example projects."""
from __future__ import annotations

import argparse
import json
from pathlib import Path, PurePosixPath
import subprocess
import sys
import uuid
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/"Tools"))
from kits import KIT, sample_entries, starter_entries
from release import digest, files, require


def members(z):
    seen = set()
    for info in z.infolist():
        text = info.filename.replace("\\","/")
        path = PurePosixPath(text)
        require(path.as_posix() == text and not path.is_absolute() and
                not any(p in ("..",".","") or ":" in p or p.endswith((" ", ".")) for p in path.parts),
                "Unexpected member "+text)
        require(not info.is_dir() and text.lower() not in seen, "Duplicate or directory "+text)
        require(not (set(path.parts) & {"Saved","Logs","Crashes",".git",".work","__pycache__"}), "Transient file "+text)
        seen.add(text.lower())
        yield text, info


def exact(path, entries):
    with ZipFile(path) as z:
        index = dict(members(z))
        for src, key in entries:
            require(key in index, "Missing "+key)
            payload = src if isinstance(src, bytes) else src.read_bytes()
            require(z.read(index.pop(key)) == payload, "Out of date "+key)
        require(not index, "Unexpected members "+str(tuple(index)[:5]))


def audit(out, extract=False, deploy=None):
    expected = {"HushDock-UE5.9-Source.zip","HushDock-Windows.zip"}
    for mod in KIT:
        expected.update(mod+"-"+s+".zip" for s in ("Source","Example","Ready-UE5.9-Win64","UE5.9-Win64"))
    items = (out/"SHA256SUMS.txt").read_text(encoding="utf-8-sig").splitlines()
    hashes = {name: sha for sha, name in (row.split("  ",1) for row in items)}
    require(expected == set(hashes) and len(items) == len(expected), "Expected 10 named packages and exactly one digest each")
    for name in sorted(expected):
        require(digest(out/name) == hashes[name], "SHA mismatch "+name)
        with ZipFile(out/name) as z:
            index = dict(members(z))
            require(z.testzip() is None, "CRC mismatch "+name)
            print("PASS ", name, len(index), "files")
    windows = json.loads((ROOT/"Docs/Measured/windows-archive.json").read_text(encoding="utf-8-sig"))
    require(hashes["HushDock-Windows.zip"] == windows["sha256"], "Windows launch proof and archive differ")
    with ZipFile(out/"HushDock-Windows.zip") as z:
        index = dict(members(z))
        require("Windows/HushDock.exe" in index and "Windows/HushDock/Binaries/Win64/HushDock.exe" in index and
                any(p.startswith("Windows/HushDock/Content/Paks/") and p.endswith(".pak") for p in index),
                "Missing launch files")
        require(z.read(index["试玩说明.txt"]) == (ROOT/"Tools/试玩说明.txt").read_bytes(), "Guide differs")
    for mod in KIT:
        pkg = ROOT/"Plugins"/mod
        exact(out/(mod+"-Source.zip"), [(p,p.relative_to(pkg.parent).as_posix()) for p in files(pkg)])
        assets = sample_entries(mod)
        exact(out/(mod+"-Example.zip"), assets)
        installed = out/(mod+"-UE5.9-Win64.zip")
        with ZipFile(installed) as z:
            info = dict(members(z))
            require(mod+"/Binaries/Win64/UnrealEditor-"+mod+".dll" in info, "No editor plugin")
            for conf in ("Development","Shipping"):
                links = [k for k in info if "/UnrealGame/"+conf+"/" in k]
                require(any(k.endswith(".precompiled") for k in links) and
                        any(k.endswith(".obj") and info[k].file_size > 1000 for k in links),
                        f"Missing {conf} inputs")
        archive = mod+"-Ready-UE5.9-Win64.zip"
        exact(out/archive,starter_entries(mod,installed,assets))
        for mode in ("Editor","Win64"):
            report = json.loads((ROOT/"Examples/Reports"/f"{mod}-{mode}.json").read_text(encoding="utf-8-sig"))
            require(report["sha256"] == hashes[archive], mod+" archive changed since "+mode+" test")
    source = out/"HushDock-UE5.9-Source.zip"
    project = [ROOT / f for f in ("README.md", "HushDock.uproject", ".gitignore")]
    for folder in ("Source","Config","Content","Plugins","Tools","Tests","Docs","Examples"):
        project.extend(files(ROOT/folder))
    exact(source,[(f,"HushDock/"+f.relative_to(ROOT).as_posix()) for f in project])
    if extract:
        folder = ROOT/".work"/"Audit"/uuid.uuid4().hex[:10]
        folder.mkdir(parents=True,exist_ok=False)
        with ZipFile(source) as z:
            z.extractall(folder)
        for cmd in ([sys.executable,"-B","-X","utf8","Tests/verify.py"], ["node","Tests/page.cjs"]):
            subprocess.run(cmd, cwd=folder/"HushDock",check=True)
        print("PASS  independent extracted source audit",folder)
    if deploy:
        require(not deploy.exists(), "Deploy to an unused directory only")
        deploy.mkdir(parents=True,exist_ok=False)
        for mod in KIT:
            with ZipFile(out/(mod+"-Ready-UE5.9-Win64.zip")) as z:
                z.extractall(deploy)
                for name, info in members(z):
                    require((deploy/name).read_bytes() == z.read(info), "Bad extraction "+name)
            print("READY",deploy/mod/("Try"+mod+".uproject"))
    print("PASS  manifest, CRC, source bytes, asset and build records, installed plugins and ready hosts")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--release",type=Path,default=ROOT/"Release")
    p.add_argument("--extract",action="store_true")
    p.add_argument("--deploy-ready",type=Path)
    a = p.parse_args()
    audit(a.release,a.extract,a.deploy_ready)
