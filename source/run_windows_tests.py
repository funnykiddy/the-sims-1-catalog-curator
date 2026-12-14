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
    "verify_dynamic_windows",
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
            return test, exe, result

        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            built = list(pool.map(compile_test, tests))
        failures = []
        for test, exe, compile_result in built:
            if compile_result.returncode:
                print("COMPILE FAILED:", test.name, flush=True)
                print(compile_result.stdout + compile_result.stderr, flush=True)
                failures.append(f"{test.name} compilation (exit {compile_result.returncode})")
                continue
            print("COMPILED:", test.name, flush=True)
            if args.run and test.stem in SELF_CONTAINED:
                print("RUNNING:", test.name, flush=True)
                try:
                    result = subprocess.run([str(exe)], timeout=180)
                    if result.returncode:
                        failures.append(f"{test.name} execution (exit {result.returncode})")
                except subprocess.TimeoutExpired:
                    failures.append(f"{test.name} execution (timeout)")
                except OSError as error:
                    failures.append(f"{test.name} execution ({error})")
            else:
                reason = "external fixture required" if args.run else "cross-compile only"
                print("NOT EXECUTED:", test.name, "(" + reason + ")", flush=True)
        if failures:
            raise SystemExit("Windows integration failures:\n- " + "\n- ".join(failures))


if __name__ == "__main__":
    main()
