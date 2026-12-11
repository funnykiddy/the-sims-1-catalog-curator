"""Compile all Windows integration tests; run self-contained cases on Windows.

External fixture cases are compiled and explicitly reported as not executed.
No game folder, user preferences or real backup vault is used by executed tests.
"""

from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import os
import subprocess
import tempfile
from toolchain import zig_path, windows_command

SELF_CONTAINED = {
    "verify_maintenance_windows",
    "verify_folder_readonly_windows",
    "verify_readonly_windows",
    "verify_backup_management_windows",
    "verify_content_inventory_windows",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig")
    parser.add_argument(
        "--run", action="store_true", help="Execute self-contained tests on Windows"
    )
    parser.add_argument("--jobs", type=int, default=2)
    args = parser.parse_args()
    if args.run and os.name != "nt":
        parser.error("--run requires native Windows; cross-compilation does not verify execution")
    if not 1 <= args.jobs <= 4:
        parser.error("--jobs must be between 1 and 4")
    zig = zig_path(args.zig)
    source = Path(__file__).resolve().parent
    tests = sorted(source.glob("verify_*_windows.cpp"))
    if not SELF_CONTAINED <= {test.stem for test in tests}:
        raise RuntimeError("A required self-contained Windows test is missing")
    with tempfile.TemporaryDirectory(prefix="curator-windows-tests-") as tmp:
        # Use the same Windows controls manifest as the application.
        resources = Path(tmp) / "app.res"
        subprocess.run(
            [zig, "rc", "/c", "65001", "/fo", str(resources), "app.rc"],
            cwd=source,
            check=True,
        )

        def compile_test(test):
            exe = Path(tmp) / (test.stem + ".exe")
            result = subprocess.run(
                windows_command(zig, test, exe, extra=[resources]), capture_output=True, text=True
            )
            if result.returncode:
                raise RuntimeError(test.name + "\n" + result.stdout + result.stderr)
            return test, exe

        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            built = list(pool.map(compile_test, tests))
        for test, exe in built:
            print("COMPILED:", test.name, flush=True)
            if args.run and test.stem in SELF_CONTAINED:
                subprocess.run([str(exe)], check=True, timeout=180)
            else:
                reason = "external fixture required" if args.run else "cross-compile only"
                print("NOT EXECUTED:", test.name, "(" + reason + ")", flush=True)


if __name__ == "__main__":
    main()
