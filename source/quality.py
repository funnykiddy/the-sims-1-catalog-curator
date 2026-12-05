"""Check committed formatting and analyze selected portable policy units.

Formatting is read-only by default. --fix changes layout only. Static analysis
is a bounded policy/ownership check, not a full GUI or security verification.
"""

from pathlib import Path
import argparse
import shutil
import subprocess

POLICY_UNITS = [
    "verify_ownership.cpp",
    "verify_folder_readonly.cpp",
    "verify_readonly.cpp",
    "verify_selection.cpp",
    "verify_geometry.cpp",
]


def tool(name, explicit=None):
    executable = explicit or shutil.which(name)
    if not executable:
        raise RuntimeError(f"{name} is required; install requirements-dev.txt or supply its path")
    return str(Path(executable).resolve())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--clang-format")
    parser.add_argument("--clang-tidy")
    parser.add_argument("--ruff")
    parser.add_argument("--fix", action="store_true")
    parser.add_argument("--tidy", action="store_true")
    args = parser.parse_args()
    source = Path(__file__).resolve().parent
    root = source.parent
    formatter = tool("clang-format", args.clang_format)
    version = subprocess.check_output([formatter, "--version"], text=True).strip()
    if "version 19.1.7" not in version:
        raise RuntimeError("Formatting requires clang-format 19.1.7 for reproducible output")
    cpp = sorted(p for p in source.iterdir() if p.suffix in {".cpp", ".hpp", ".h"})
    flags = ["-i"] if args.fix else ["--dry-run", "--Werror"]
    subprocess.run([formatter, *flags, *map(str, cpp)], cwd=root, check=True)
    ruff = tool("ruff", args.ruff)
    subprocess.run(
        [ruff, "format", *([] if args.fix else ["--check"]), str(source)], cwd=root, check=True
    )
    subprocess.run([ruff, "check", str(source)], cwd=root, check=True)
    if args.tidy:
        analyzer = tool("clang-tidy", args.clang_tidy)
        for name in POLICY_UNITS:
            subprocess.run([analyzer, str(source / name), "--", "-std=c++17"], cwd=root, check=True)


if __name__ == "__main__":
    main()
