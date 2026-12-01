"""Run the standalone backup rotation test in an x86 Visual Studio developer prompt."""
from pathlib import Path
import subprocess
import tempfile


def main():
    plugin = Path(__file__).resolve().parents[1]
    compile_flags = ["cl", "/nologo", "/std:c++17", "/O2", "/MT", "/W4", "/WX",
                     "/EHsc", "/DUNICODE", "/D_UNICODE"]
    with tempfile.TemporaryDirectory(prefix="riftstone-retention-") as tmp:
        work = Path(tmp)
        saves = work / "saves"
        saves.mkdir()
        subprocess.run([*compile_flags, "/c", plugin / "src/save_backup.cpp"], cwd=work, check=True)
        subprocess.run([*compile_flags, plugin / "test/retention_test.cpp", "/Fe:retention_test.exe",
                        "/link", "advapi32.lib"], cwd=work, check=True)
        for phase in ("write", "prune"):
            subprocess.run([work / "retention_test.exe", phase, saves], cwd=work, check=True)


if __name__ == "__main__":
    main()
