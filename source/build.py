"""Build the independent native x64 application with Zig 0.14.1.

Usage (Windows or Linux): python build.py --zig /path/to/zig[.exe]
No downloads, binary patching, or original program files are used.
"""

from pathlib import Path
import argparse
import hashlib
import subprocess
from toolchain import zig_path, windows_command


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--zig")
    p.add_argument("--output", type=Path)
    a = p.parse_args()
    source = Path(__file__).resolve().parent
    output = (a.output or source.parent / "TheSims1CatalogCurator.exe").resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    resources = source.parent / "build" / "app.res"
    resources.parent.mkdir(exist_ok=True)
    zig = zig_path(a.zig)
    subprocess.run(
        [zig, "rc", "/c", "65001", "/fo", str(resources), "app.rc"], cwd=source, check=True
    )
    subprocess.run(
        windows_command(
            zig, source / "app.cpp", output, gui=True, optimize="-O2", extra=[resources]
        ),
        cwd=source,
        check=True,
    )
    print(f"Built {output.name}: {output.stat().st_size:,} bytes")
    print("SHA-256:", hashlib.sha256(output.read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
