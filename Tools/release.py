"""Prepare local release archives. Never publish, commit or upload any files."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from kits import sample_entries, starter_entries

ROOT = Path(__file__).resolve().parents[1]
PLUGINS = ("PortEcho", "ShadeWatch")
OMIT = {"Saved", "Binaries", "Intermediate", "DerivedDataCache", "__pycache__", ".idea", ".vs", ".git", ".work"}


def require(ok, text):
    if not ok:
        raise ValueError(text)


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for data in iter(lambda: f.read(1048576), b""):
            h.update(data)
    return h.hexdigest()


def files(root, omit=OMIT):
    for child in sorted(root.iterdir()):
        if child.name in omit or child.name == "mixer-ab.wav" or child.is_symlink() or child.name.startswith("._"):
            continue
        if child.is_dir():
            yield from files(child, omit)
        elif child.is_file() and child.suffix.lower() not in (".log", ".pyc", ".tmp", ".bak"):
            yield child


def write_zip(out, entries, level=6):
    entries = list(entries)
    require(len(entries) > 0, "Empty release")
    require(len({n for f,n in entries}) == len(entries), "Overlapping zip paths")
    for _,name in entries:
        require(not name.startswith("/") and ".." not in name and ":" not in name and
                "\\" not in name, "Not a relative zip path " + name)
    tmp = out.with_suffix(".building")
    with ZipFile(tmp, "w", compression=ZIP_DEFLATED, compresslevel=level, allowZip64=True) as archive:
        for f,n in entries:
            if isinstance(f, bytes):
                # In-memory entries have no filesystem timestamp. Never let clock time change the Ready digest.
                item = ZipInfo(n, (2026, 1, 1, 0, 0, 0))
                archive.writestr(item, f, compress_type=ZIP_DEFLATED, compresslevel=level)
            else:
                archive.write(f, n)
    with ZipFile(tmp) as archive:
        require(archive.testzip() is None, "CRC verification failed")
        require(len(archive.infolist()) == len(entries), "Archive file count")
        for f,n in entries:
            require(archive.getinfo(n).file_size == (len(f) if isinstance(f, bytes) else f.stat().st_size), "Size mismatch " + n)
    tmp.replace(out)
    print(out.name, len(entries), "files", out.stat().st_size, "bytes")
    return out


def source_archives(out, full=True):
    for mod in PLUGINS:
        plug = ROOT / "Plugins" / mod
        entries = [(f, f.relative_to(plug.parent).as_posix()) for f in files(plug)]
        yield write_zip(out / (mod+"-Source.zip"), entries)
    if full:
        subprocess.run([sys.executable, "-X", "utf8", str(ROOT / "Tests/verify.py")], check=True)
        project = [ROOT / f for f in ("README.md", "LICENSE", "HushDock.uproject", ".gitignore")]
        for folder in ("Source", "Config", "Content", "Plugins", "Tools", "Tests", "Docs", "Examples"):
            project.extend(files(ROOT / folder))
        yield write_zip(out / "HushDock-UE5.9-Source.zip",
                        ((f, "HushDock/"+f.relative_to(ROOT).as_posix()) for f in project))


def windows(work, out):
    root = work / "Pack/Windows"
    require((root / "HushDock.exe").is_file(), "Bootstrapper not built")
    require((root / "HushDock/Binaries/Win64/HushDock.exe").is_file(), "Game binary not built")
    require(any((root / "HushDock/Content/Paks").glob("*.pak")), "Missing cooked assets")
    for mode in ("PackTest", "PackShots", "PackAudio"):
        log = work / (mode + ".log")
        require(log.stat().st_mtime >= (root/"HushDock/Binaries/Win64/HushDock.exe").stat().st_mtime
                and "HUSH_DONE ok=1" in log.read_text(encoding="utf-8-sig", errors="replace"),
                "No matching successful " + mode + " result")
    entries = []
    for f in files(root, {"Saved", "Crashes", "Logs", "DerivedDataCache", "Intermediate", ".vs"}):
        if f.suffix.lower() in (".pdb", ".exp", ".lib", ".map", ".obj"):
            continue
        if f.parent == root and f.name.startswith("Manifest_"):
            continue
        entries.append((f, "Windows/" + f.relative_to(root).as_posix()))
    entries.append((ROOT/"Tools/试玩说明.txt","试玩说明.txt"))
    return write_zip(out/"HushDock-Windows.zip", entries, level=3)


def installed(work, out):
    for mod in PLUGINS:
        packages = sorted((work/"PluginBuilds").glob(mod+"-*/"+mod+"-UE5.9-Win64.zip"),
                          key=lambda p: p.stat().st_mtime)
        require(packages, "Build an installed " + mod + " first")
        path = packages[-1]
        host = path.parent
        report = json.loads((host/"Report/index.json").read_text(encoding="utf-8-sig"))
        require(report["succeeded"] >= 2 and not report["failed"] and not report["notRun"], mod+" host test")
        with ZipFile(path) as archive:
            # BuildPlugin stores platform-specific link inputs. Keep them for packaging Blueprint projects.
            names = {n.replace("\\", "/"): n for n in archive.namelist()}
            require(archive.testzip() is None, mod + " CRC mismatch")
            require(mod+"/Binaries/Win64/UnrealEditor-"+mod+".dll" in names, mod+" editor binary")
            cfg = json.loads(archive.read(names[mod+"/"+mod+".uplugin"]).decode("utf-8-sig"))
            require(cfg["Installed"] and cfg["EngineVersion"].startswith("5.9."), mod+" not an installed build")
            require(cfg.get("EnabledByDefault") is False, mod + " missing hybrid target opt-in")
            require(archive.read(names[mod+"/README.md"]) == (ROOT/"Plugins"/mod/"README.md").read_bytes(),
                    mod + " stale guide")
            for config in ("Development","Shipping"):
                require(any("/"+config+"/" in p and p.endswith(".precompiled") for p in names),
                        mod+" missing "+config+" link inputs")
            for relative in files(ROOT/"Plugins"/mod/"Source"):
                key = relative.relative_to(ROOT/"Plugins").as_posix()
                require(archive.read(names[key]) == relative.read_bytes(), "Installed source out of date " + key)
        dst = out / path.name
        if dst.resolve() != path.resolve():
            shutil.copyfile(path, dst)
        require(digest(dst) == digest(path), "Copy mismatch")
        print(dst.name, cfg["EngineVersion"], report["succeeded"], "host tests,", dst.stat().st_size, "bytes")
        yield dst


def manifest(out):
    body = "".join(f"{digest(path)}  {path.name}\n" for path in sorted(out.glob("*.zip"))
                   if path.name.startswith(("PortEcho-", "ShadeWatch-", "HushDock-")))
    (out/"SHA256SUMS.txt").write_text(body, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", type=Path, default=ROOT/"Release")
    parser.add_argument("--work", type=Path)
    parser.add_argument("--kind", choices=("source", "plugins", "win64", "installed", "examples", "ready"), default="source")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    if args.kind in ("source","plugins"):
        list(source_archives(args.out, args.kind == "source"))
    elif args.kind in ("examples", "ready"):
        for mod in PLUGINS:
            assets = sample_entries(mod)
            write_zip(args.out / (mod + "-Example.zip"), assets)
            if args.kind == "ready":
                prebuilt = args.out / (mod + "-UE5.9-Win64.zip")
                require(prebuilt.is_file(), "First run --kind installed --work <directory>")
                write_zip(args.out / (mod + "-Ready-UE5.9-Win64.zip"), starter_entries(mod, prebuilt, assets))
    elif not args.work:
        parser.error("Use --work <directory> for binary releases")
    elif args.kind == "win64":
        windows(args.work, args.out)
    elif args.kind == "installed":
        list(installed(args.work, args.out))
    manifest(args.out)


if __name__ == "__main__":
    main()
