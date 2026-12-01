"""Build the portable Python/HTML Toolkit from a clean public source checkout or export.

    python tools/build_full_toolkit.py --out PATH/TO/Riftstone-Toolkit-1.0.9.zip

No Player, vendor, game, cached build or installed runtime files are inputs.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import tempfile
import tomllib
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PREFIX = "riftstone/"


def inputs(root: Path) -> dict[str, Path]:
    files = {
        "README.md": root / "docs/toolkit.md",
        **{name: root / name for name in
           ("Riftstone.cmd", "RiftstoneAudio.cmd", "LICENSE", "THIRD-PARTY-NOTICES.md", "nyr.json")},
    }
    patterns = ("src/riftstone/*.py", "src/riftstone/rules/*.py",
                "src/riftstone/data/*.json", "src/riftstone/data/*.json.gz", "src/riftstone/data/*.cmd",
                "src/riftstone/studio/*.html", "src/riftstone/studio/*.svg",
                "src/riftstone/studio/fonts/*.woff2", "src/riftstone/studio/fonts/*.txt",
                "rules/*.nyr", "docs/*.md")
    for pattern in patterns:
        for path in sorted(root.glob(pattern)):
            if path.name != "toolkit.md":
                files[path.relative_to(root).as_posix()] = path
    return files


def write_member(z: zipfile.ZipFile, name: str, data: bytes) -> None:
    member = zipfile.ZipInfo(PREFIX + name, (1980, 1, 1, 0, 0, 0))
    member.create_system = 3
    member.external_attr = 0o100644 << 16
    z.writestr(member, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)


def build(root: Path, out: Path) -> None:
    version = tomllib.loads((root / "pyproject.toml").read_text(encoding="utf-8"))["project"]["version"]
    manifest = {}
    with tempfile.TemporaryDirectory(dir=out.parent) as temp:
        staging = Path(temp) / "toolkit.zip"
        with zipfile.ZipFile(staging, "w") as z:
            for name, path in sorted(inputs(root).items()):
                data = path.read_bytes()
                if path.suffix.lower() not in {".gz", ".woff2"}:
                    data = data.replace(b"\r\n", b"\n")
                    if path.suffix.lower() == ".cmd":
                        data = data.replace(b"\n", b"\r\n")
                write_member(z, name, data)
                manifest[name] = hashlib.sha256(data).hexdigest()
            release = {"name": "riftstone", "version": version, "files": manifest}
            write_member(z, "RELEASE-MANIFEST.json", (json.dumps(release, indent=2) + "\n").encode())
        with zipfile.ZipFile(staging) as z:
            if z.testzip() is not None:
                raise ValueError("ZIP CRC check failed")
        # Exclusive create preserves existing release files across platforms.
        with out.open("xb") as dest, staging.open("rb") as src:
            shutil.copyfileobj(src, dest)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    build(ROOT, args.out)
    print(f"{args.out.name}  {hashlib.sha256(args.out.read_bytes()).hexdigest()}")
