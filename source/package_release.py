"""Create deterministic Preview/Source ZIPs from the validated application tree.

Includes source, licenses, docs and committed quality/CI config. Refuses game/image
assets and compiled developer outputs. Does not claim tests or hosted CI have run.
"""

from pathlib import Path
from datetime import date
import argparse
import hashlib
import re
import subprocess
import sys
import zipfile

CONFIG = {".clang-format", ".clang-tidy", ".gitattributes", ".github/workflows/ci.yml"}
COMPILED = {".exe", ".dll", ".o", ".obj", ".res", ".pdb", ".pyc"}
ASSETS = {".iff", ".wll", ".flr", ".far", ".zip", ".bmp", ".png", ".webp"}


def main():
    if not __debug__:
        raise RuntimeError("Release verification requires Python without optimization")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path)
    args = parser.parse_args()
    source = Path(__file__).resolve().parent
    root = source.parent
    output = (args.output_dir or root.parent).resolve()
    if output == root or root in output.parents:
        raise RuntimeError("Store release outputs outside the application source tree")
    output.mkdir(parents=True, exist_ok=True)
    identity = (source / "version.h").read_text()
    version = re.search(r'^#define\s+CURATOR_VERSION\s+"([^"]+)"', identity, re.M).group(1)
    if not re.fullmatch(r"[A-Za-z0-9_.-]+", version):
        raise RuntimeError("Version must be a safe release filename component")
    updated = date.fromisoformat(re.search(r'CURATOR_UPDATED_ISO\s+"([^"]+)"', identity).group(1))
    stamp = (updated.year, updated.month, updated.day, 0, 0, 0)
    exe = root / "TheSims1CatalogCurator.exe"
    subprocess.run([sys.executable, str(source / "verify_binary.py"), str(exe)], check=True)
    paths = []
    for path in sorted(root.rglob("*")):
        rel = path.relative_to(root)
        if not path.is_file() or "build" in rel.parts or "__pycache__" in rel.parts:
            continue
        if any(p.startswith(".") for p in rel.parts) and rel.as_posix() not in CONFIG:
            continue
        if path.suffix.lower() in COMPILED or rel.as_posix() == "SOURCE_SHA256SUMS.txt":
            continue
        if path.suffix.lower() in ASSETS:
            raise RuntimeError("Refusing to package an asset: " + str(rel))
        paths.append(path)
    included = {p.relative_to(root).as_posix() for p in paths}
    if not CONFIG <= included:
        raise RuntimeError("Required quality/CI configuration is missing")
    manifest = root / "SOURCE_SHA256SUMS.txt"
    manifest.write_text(
        "".join(
            hashlib.sha256(p.read_bytes()).hexdigest()
            + "  "
            + p.relative_to(root).as_posix()
            + "\n"
            for p in paths
        ),
        encoding="utf-8",
    )
    paths.append(manifest)
    for flavor in ("Preview", "Source"):
        target = output / ("TheSims1CatalogCurator_" + version + "_" + flavor + ".zip")
        if target.exists():
            raise RuntimeError("Release output already exists: " + str(target))
        entries = sorted(paths + ([exe] if flavor == "Preview" else []))
        with zipfile.ZipFile(target, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for path in entries:
                info = zipfile.ZipInfo(
                    "TheSims1CatalogCurator/" + path.relative_to(root).as_posix(), stamp
                )
                info.compress_type = zipfile.ZIP_DEFLATED
                info.create_system = 3
                info.external_attr = 0o100644 << 16
                z.writestr(info, path.read_bytes(), compresslevel=9)
        with zipfile.ZipFile(target) as z:
            if z.testzip() is not None:
                raise RuntimeError("ZIP integrity check failed")
            assert len(z.namelist()) == len(entries) == len(set(z.namelist()))
            assert sum(n.endswith(".exe") for n in z.namelist()) == (flavor == "Preview")
            for path in entries:
                assert (
                    z.read("TheSims1CatalogCurator/" + path.relative_to(root).as_posix())
                    == path.read_bytes()
                )
            for line in manifest.read_text().splitlines():
                digest, name = line.split("  ", 1)
                assert (
                    hashlib.sha256(z.read("TheSims1CatalogCurator/" + name)).hexdigest() == digest
                )
        print(f"VERIFIED: {target.name}: {len(entries)} entries, {target.stat().st_size:,} bytes")
        print("SHA-256:", hashlib.sha256(target.read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
