"""Apply the Riftstone 1.0.8 toolkit hotfix over the official 1.0.6 or 1.0.7 files."""
import hashlib
import json
import os
import shutil
import sys
import tempfile
from pathlib import Path


TARGETS = ("Riftstone.cmd", "pyproject.toml", "src/riftstone/__init__.py", "src/riftstone/ddo.py",
           "src/riftstone/game.py", "src/riftstone/studio.py", "src/riftstone/data/start_here.cmd", "src/riftstone/package.py")
BUNDLE = Path(__file__).resolve().parent


def checksum(path):
    return hashlib.sha256(path.read_bytes().replace(b"\r\n", b"\n")).hexdigest()


def replace_file(source, target):
    with tempfile.NamedTemporaryFile(dir=target.parent, prefix=".riftstone-", delete=False) as staged:
        staged_path = Path(staged.name)
    try:
        shutil.copy2(source, staged_path)
        os.replace(staged_path, target)
    finally:
        staged_path.unlink(missing_ok=True)


def apply(root):
    root = root.resolve(strict=True)
    if not (root / "src/riftstone/__init__.py").is_file():
        raise ValueError("Choose the 1.0.6 or 1.0.7 toolkit folder containing Riftstone.cmd and src.")
    manifest = json.loads((BUNDLE / "patch.json").read_text(encoding="utf-8"))
    if set(manifest) != set(TARGETS):
        raise ValueError("Incomplete update package. Extract the complete toolkit update ZIP.")
    lock = root / ".riftstone-update.lock"
    try:
        lock.mkdir()
    except FileExistsError:
        raise ValueError("Another update is in progress or was interrupted. Check its backup before retrying.")
    try:
        changes = []
        for name in TARGETS:
            target = root / name
            source = BUNDLE / "update" / name
            if target.resolve() != target or not target.is_file():
                raise ValueError("Missing or redirected toolkit file: " + name)
            if checksum(source) != manifest[name]["after"]:
                raise ValueError("Update file failed verification: " + name)
            current = checksum(target)
            if current == manifest[name]["after"]:
                continue
            if current not in manifest[name]["before"]:
                raise ValueError("This file differs from the supported 1.0.6/1.0.7 releases: " + name +
                                 ". Keep this copy and update a fresh v1.0.6 toolkit instead.")
            changes.append(name)
        if not changes:
            print("Toolkit 1.0.8 is already installed.")
            return
        backup = Path(tempfile.mkdtemp(dir=root, prefix="riftstone-backup-before-1.0.8-"))
        for name in changes:
            destination = backup / name
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(root / name, destination)
        written = []
        try:
            for name in changes:
                replace_file(BUNDLE / "update" / name, root / name)
                written.append(name)
                if checksum(root / name) != manifest[name]["after"]:
                    raise OSError("Post-install check failed: " + name)
        except (OSError, KeyboardInterrupt):
            for name in reversed(written):
                replace_file(backup / name, root / name)
            raise
        print("Toolkit 1.0.8 installed. Your previous files are in " + str(backup))
    finally:
        lock.rmdir()


if __name__ == "__main__":
    try:
        location = sys.argv[1] if len(sys.argv) == 2 else input("1.0.6 or 1.0.7 toolkit folder: ").strip().strip('"')
        if not location:
            raise ValueError("No toolkit folder selected.")
        apply(Path(location))
    except (OSError, ValueError) as err:
        print(str(err), file=sys.stderr)
        raise SystemExit(1)
