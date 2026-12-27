"""Compile the program for the Mac and pack it, with its start script, into one file to double-click.

Usage: bake.py <output.command>. Needs macOS with the Xcode command line tools.
"""

from pathlib import Path
import gzip
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent


def main():
    output = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as folder:
        program = Path(folder) / "stopwatch-monitor"
        subprocess.run(["/usr/bin/xcrun", "--sdk", "macosx", "clang", "-Os", "-Wall", "-Wextra", "-Werror",
                        "-arch", "arm64", "-mmacosx-version-min=13.0", str(HERE / "stopwatch_monitor.c"),
                        "-framework", "IOKit", "-framework", "CoreFoundation", "-Wl,-x", "-o", str(program)],
                       check=True)
        code = gzip.compress(program.read_bytes(), mtime=0)
    script = (HERE / "start.sh").read_text(encoding="utf-8")
    # The script contains its own length, and that changes the length.
    offset = 0
    while offset != (length := len(script.replace("@OFFSET@", str(offset)).encode("utf-8")) + 1):
        offset = length
    output.write_bytes(script.replace("@OFFSET@", str(offset)).encode("utf-8") + code)


if __name__ == "__main__":
    main()
