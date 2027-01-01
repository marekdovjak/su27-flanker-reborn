"""Compiles what tests/symbian/build-gcc14.cmd wrote down for the player alone: only what changed, several at a time.

    python -I tools/symbian/compile-changed.py LIST PACKAGE [OTHER...]

LIST has three lines a source: the object, the source, the compiler's command without the two. Visual Studio's own Ninja
does the work (REBORN_JOBS at a time, 4), by the headers the compiler names and by the command. Ends with 10 when nothing
was compiled and PACKAGE is newer than every object and every OTHER (what else it is made of), else with Ninja's code.
"""

import os
import subprocess
import sys
from pathlib import Path


def ninja() -> str:
    """The Ninja of the newest Visual Studio, as tools/msvc.cmd takes it, without the seconds its environment costs."""
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    found = subprocess.run(
        [str(vswhere), "-latest", "-products", "*", "-find", r"Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"],
        capture_output=True, text=True, timeout=60).stdout.split("\n")[0].strip()
    return found or "ninja"


def path(text: str) -> str:
    return text.replace("$", "$$").replace(":", "$:").replace(" ", "$ ")


def main() -> int:
    list_file, package, others = Path(sys.argv[1]), Path(sys.argv[2]), [Path(word) for word in sys.argv[3:]]
    lines = list_file.read_text(encoding="utf-8").splitlines()
    sources = [tuple(line.strip() for line in lines[i:i + 3]) for i in range(0, len(lines), 3)]
    text = ["rule compile", "  command = $how -MMD -MF $out.d -c $in -o $out", "  depfile = $out.d", "  deps = gcc",
            "  description = $in"]
    for made, source, how in sources:
        text += [f"build {path(made)}: compile {path(source)}", f"  how = {how.replace('$', '$$')}"]
    folder = list_file.parent
    (folder / "build.ninja").write_text("\n".join(text) + "\n", encoding="utf-8")
    jobs = os.environ.get("REBORN_JOBS", "4")
    # Many errors at once, as Visual Studio lists them, not the first one alone.
    code = subprocess.run([ninja(), "-C", str(folder), "-j", jobs, "-k", "20", "--quiet"]).returncode
    if code != 0:
        return code if code != 10 else 1
    newest = max(file.stat().st_mtime for file in [Path(made) for made, _, _ in sources] + others)
    if package.exists() and package.stat().st_mtime > newest:
        print(f"{package.name}: nothing has changed")
        return 10
    return 0


if __name__ == "__main__":
    sys.exit(main())
