import hashlib
import json
import os
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

from riftstone import ddoskins
from riftstone.errors import RiftError

ROOT = Path(__file__).resolve().parents[1]


class PortableToolkit(unittest.TestCase):
    def test_unconfigured_optional_toolkit_keeps_python_search_path(self):
        before = list(sys.path)
        with mock.patch.dict(os.environ, {"DDON_HOME": ""}), mock.patch.dict(sys.modules, {"ddon": None}):
            with self.assertRaisesRegex(RiftError, "RIFTSTONE_DDO"):
                ddoskins.ddon_arc()
        self.assertEqual(before, sys.path)

    def test_user_supplied_optional_toolkit(self):
        with tempfile.TemporaryDirectory() as temp:
            package = Path(temp) / "src" / "ddon"
            package.mkdir(parents=True)
            for module in ("__init__", "arc", "paths"):
                (package / (module + ".py")).write_text("", encoding="utf-8")
            before = list(sys.path)
            with mock.patch.dict(os.environ, {"DDON_HOME": temp}), mock.patch.dict(sys.modules):
                for name in ("ddon", "ddon.arc", "ddon.paths"):
                    sys.modules.pop(name, None)
                arc, paths = ddoskins.ddon_arc()
                self.assertEqual(Path(arc.__file__).parent, package)
                self.assertEqual(Path(paths.__file__).parent, package)
            self.assertEqual(before, sys.path)

    def test_clean_extraction_manifest_and_cli(self):
        with tempfile.TemporaryDirectory() as temp:
            base = Path(temp)
            archive = base / "toolkit.zip"
            command = [sys.executable, "-B", str(ROOT / "tools" / "build_full_toolkit.py"), "--out"]
            subprocess.run([*command, archive], check=True, capture_output=True)
            second = base / "second.zip"
            subprocess.run([*command, second], check=True, capture_output=True)
            self.assertEqual(archive.read_bytes(), second.read_bytes())
            with zipfile.ZipFile(archive) as z:
                manifest = json.loads(z.read("riftstone/RELEASE-MANIFEST.json"))
                members = set(z.namelist())
                self.assertEqual(members, {"riftstone/" + p for p in manifest["files"]} |
                                 {"riftstone/RELEASE-MANIFEST.json"})
                self.assertEqual(z.testzip(), None)
                for path, digest in manifest["files"].items():
                    data = z.read("riftstone/" + path)
                    self.assertEqual(hashlib.sha256(data).hexdigest(), digest, path)
                    self.assertNotIn(Path(path).suffix.lower(), {".exe", ".dll", ".asi", ".pdb", ".pyc"})
                    self.assertFalse(data.startswith(b"MZ"), path)
                z.extractall(base / "New Toolkit")
            toolkit = base / "New Toolkit" / "riftstone"
            env = dict(os.environ, PYTHONPATH=str(toolkit / "src"), RIFTSTONE_HOME=str(base / "home"))
            def run(*args):
                return subprocess.run([sys.executable, "-B", "-m", "riftstone", *args], env=env, cwd=base,
                                      check=True, capture_output=True, text=True)
            self.assertIn(manifest["version"], run("--version").stdout)
            run("new", "My First Mod", "--here", "--game", "ddda")
            self.assertTrue((base / "My First Mod" / "riftstone-mod.json").is_file())
            self.assertTrue((toolkit / "src/riftstone/studio/index.html").is_file())
            if os.name == "nt":
                # Ordinary same-named files in a mod workspace must not replace the shipped package.
                (base / "riftstone.py").write_text("", encoding="utf-8")
                inherited = base / "unrelated Python project"
                inherited.mkdir()
                (inherited / "argparse.py").write_text("", encoding="utf-8")
                env["PYTHONPATH"] = str(inherited)
                def launcher(name, *args):
                    return subprocess.run(["cmd", "/d", "/c", str(toolkit / name), *args], cwd=base,
                                          env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True,
                                          timeout=30, check=True, creationflags=subprocess.CREATE_NO_WINDOW).stdout
                self.assertIn(manifest["version"], launcher("Riftstone.cmd", "--version"))
                self.assertIn("usage:", launcher("RiftstoneAudio.cmd", "--help").lower())
                launcher("Riftstone.cmd", "new", "LauncherMod", "--here", "--game", "ddda")
                self.assertTrue((base / "LauncherMod" / "riftstone-mod.json").is_file())
