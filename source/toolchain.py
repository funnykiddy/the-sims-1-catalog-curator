"""Shared, pinned Windows build commands; no downloads or installation side effects."""

from pathlib import Path
import os
import shutil
import subprocess

ZIG_VERSION = "0.14.1"
WINDOWS_LIBRARIES = ["user32", "gdi32", "ole32", "shell32", "uuid", "comctl32", "comdlg32"]


def zig_path(explicit=None):
    """Resolve an explicit path, ZIG, PATH or the optional ziglang dev package."""
    candidate = explicit or os.environ.get("ZIG") or shutil.which("zig")
    if not candidate:
        try:
            import ziglang
        except ImportError as exc:
            raise RuntimeError("Supply --zig /path/to/zig or install requirements-dev.txt") from exc
        candidate = Path(ziglang.__file__).parent / ("zig.exe" if os.name == "nt" else "zig")
    candidate = shutil.which(os.fspath(candidate)) or candidate
    executable = str(Path(candidate).resolve())
    actual = subprocess.check_output([executable, "version"], text=True).strip()
    if actual != ZIG_VERSION:
        raise RuntimeError(f"Expected Zig {ZIG_VERSION}; found {actual}")
    return executable


def windows_command(zig, source, output, *, gui=False, optimize="-O1", extra=()):
    """Compile one Windows translation unit with the same ABI/warning settings."""
    source = Path(source).resolve()
    command = [
        zig,
        "c++",
        "-target",
        "x86_64-windows-gnu",
        "-std=c++17",
        optimize,
        "-static",
        "-municode",
        "-DUNICODE",
        "-D_UNICODE",
        "-DNOMINMAX",
        "-DWIN32_LEAN_AND_MEAN",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-Wno-missing-field-initializers",
        "-ffile-prefix-map=" + str(source.parent) + "=.",
    ]
    if gui:
        command += ["-s", "-Wl,--subsystem,windows"]
    command += [str(source), *map(str, extra), "-o", str(Path(output).resolve())]
    return command + ["-l" + name for name in WINDOWS_LIBRARIES]
