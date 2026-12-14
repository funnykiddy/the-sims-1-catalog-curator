"""Run portable data-format, rendering, backup-policy and geometry tests.

Usage: python run_tests.py [--fixtures /directory/containing/the/two/paintings]
Requires a native C++17 compiler. Fixture regression scripts also require Pillow.
Does not run the Windows GUI or change any input IFF file.
"""

from pathlib import Path
import argparse
import os
import subprocess
import sys
import tempfile
from toolchain import zig_path


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", default=os.environ.get("CXX", "c++"))
    p.add_argument("--zig", help="Use the pinned Zig C++ driver for native portable tests")
    p.add_argument("--fixtures", type=Path)
    p.add_argument("--magic-bed", type=Path, help="Optional BedMagic.iff fixture (read only)")
    p.add_argument("--bed", type=Path, help="Optional hsbedtimebed.iff fixture")
    p.add_argument(
        "--legacy",
        type=Path,
        help="Optional folder containing jack.iff, SmallWoodTable1.iff and ShotGun1.iff",
    )
    p.add_argument("--stairs", type=Path, help="Optional 8DSsmldungeonstairs.iff fixture")
    p.add_argument(
        "--interactions",
        type=Path,
        help="Optional folder containing the seven interaction-editor IFF fixtures",
    )
    p.add_argument(
        "--image-export",
        type=Path,
        help="Optional folder containing the seven object-view/image-export IFF fixtures",
    )
    p.add_argument(
        "--presets",
        type=Path,
        help="Optional folder containing the seven catalog preset IFF fixtures",
    )
    p.add_argument(
        "--object-ids",
        type=Path,
        help="Optional folder containing the seven object-GUID scan IFF fixtures",
    )
    p.add_argument(
        "--id-repair",
        type=Path,
        help="Optional folder containing the cart/window conflict fixtures",
    )
    p.add_argument(
        "--surfaces",
        type=Path,
        help="Optional combined j1Walls/j1Floors fixture directory; originals are read-only inputs",
    )
    p.add_argument(
        "--object-graphics",
        type=Path,
        help="Optional folder containing Santa and elevator fixtures for graphics-only/storey checks",
    )
    p.add_argument("--sanitize", action="store_true")
    a = p.parse_args()
    compiler = [zig_path(a.zig), "c++"] if a.zig else [a.compiler]
    source = Path(__file__).resolve().parent
    env = dict(os.environ)
    if a.sanitize:
        env["ASAN_OPTIONS"] = "detect_leaks=0"
    with tempfile.TemporaryDirectory(prefix="simcat-tests-") as tmp:
        work = Path(tmp)
        for name in (
            "verify_ownership",
            "verify_folder_readonly",
            "verify_object_graphics",
            "verify_selection",
            "verify_surfaces",
            "verify_id_repair",
            "verify_object_ids",
            "verify_catalog",
            "verify_backups",
            "verify_backup_management",
            "verify_geometry",
            "verify_scan",
            "verify_readonly",
            "verify_dynamic",
            "verify_legacy",
            "verify_stairs",
            "verify_interactions",
            "verify_presets",
            "verify_image_export",
            "verify_views",
            "renderer_cli",
            "iff_write_cli",
        ):
            flags = ["-std=c++17", "-O1", "-g"]
            if os.name == "nt":
                flags += ["-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN"]
                if name in ("renderer_cli", "iff_write_cli"):
                    flags += ["-municode"]
            if a.sanitize:
                flags += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
            exe = work / (name + (".exe" if os.name == "nt" else ""))
            subprocess.run(
                [*compiler, *flags, str(source / (name + ".cpp")), "-o", str(exe)], check=True
            )
            if name in ("renderer_cli", "iff_write_cli"):
                if a.fixtures:
                    script = "verify.py" if name == "renderer_cli" else "verify_writer.py"
                    subprocess.run(
                        [sys.executable, str(source / script), str(exe), str(a.fixtures.resolve())],
                        check=True,
                        env=env,
                    )
            else:
                args = [str(exe)]
                if name in ("verify_catalog", "verify_views") and a.fixtures:
                    args += [str(a.fixtures.resolve()), str(work / (name + "-outputs"))]
                if name == "verify_dynamic" and a.magic_bed:
                    subprocess.run(
                        [str(exe), "--magic-bed", str(a.magic_bed.resolve())], check=True, env=env
                    )
                if name == "verify_dynamic" and a.bed:
                    args += [str(a.bed.resolve()), str(work / "bed-outputs")]
                if name == "verify_legacy" and a.legacy:
                    args += [str(a.legacy.resolve()), str(work / "legacy-outputs")]
                if name == "verify_stairs" and a.stairs:
                    args += [str(a.stairs.resolve()), str(work / "stairs-outputs")]
                if name == "verify_interactions" and a.interactions:
                    args += [str(a.interactions.resolve()), str(work / "interaction-outputs")]
                if name == "verify_presets" and a.presets:
                    args += [str(a.presets.resolve()), str(work / "preset-outputs")]
                if name == "verify_image_export":
                    if a.image_export:
                        args += [str(a.image_export.resolve())]
                    args += [str(work / "image-export-outputs")]
                if name == "verify_object_ids":
                    if a.object_ids:
                        args += [str(a.object_ids.resolve())]
                    args += [str(work / "object-id-outputs")]
                if name == "verify_id_repair" and a.id_repair:
                    args += [str(a.id_repair.resolve()), str(work / "id-repair-outputs")]
                if name == "verify_surfaces" and a.surfaces:
                    args += [str(a.surfaces.resolve()), str(work / "surface-outputs")]
                if name == "verify_object_graphics" and a.object_graphics:
                    args += [
                        str(a.object_graphics.resolve()),
                        str(work / "object-graphics-outputs"),
                    ]
                subprocess.run(args, check=True, env=env)
                if name == "verify_legacy" and a.legacy:
                    subprocess.run(
                        [
                            sys.executable,
                            str(source / "verify_legacy.py"),
                            str(a.legacy.resolve()),
                            str(work / "legacy-outputs"),
                        ],
                        check=True,
                    )
                if name == "verify_stairs" and a.stairs:
                    subprocess.run(
                        [
                            sys.executable,
                            str(source / "verify_stairs.py"),
                            str(a.stairs.resolve()),
                            str(work / "stairs-outputs"),
                        ],
                        check=True,
                    )
                if name == "verify_interactions" and a.interactions:
                    subprocess.run(
                        [
                            sys.executable,
                            str(source / "verify_interactions.py"),
                            str(a.interactions.resolve()),
                            str(work / "interaction-outputs"),
                        ],
                        check=True,
                    )
                if name == "verify_presets" and a.presets:
                    subprocess.run(
                        [
                            sys.executable,
                            str(source / "verify_presets.py"),
                            str(a.presets.resolve()),
                            str(work / "preset-outputs"),
                        ],
                        check=True,
                    )
                if name == "verify_image_export":
                    subprocess.run(
                        [
                            sys.executable,
                            str(source / "verify_image_export.py"),
                            str(work / "image-export-outputs"),
                        ],
                        check=True,
                    )
                if name == "verify_object_ids":
                    checks = [sys.executable, str(source / "verify_object_ids.py")]
                    if a.object_ids:
                        checks += [str(a.object_ids.resolve())]
                    subprocess.run(checks + [str(work / "object-id-outputs")], check=True)
                if name == "verify_id_repair" and a.id_repair:
                    subprocess.run(
                        [
                            sys.executable,
                            str(source / "verify_id_repair.py"),
                            str(a.id_repair.resolve()),
                            str(work / "id-repair-outputs"),
                        ],
                        check=True,
                    )
                if name == "verify_surfaces" and a.surfaces:
                    subprocess.run(
                        [
                            sys.executable,
                            str(source / "verify_surfaces.py"),
                            str(work / "surface-outputs"),
                        ],
                        check=True,
                    )
                if name == "verify_object_graphics" and a.object_graphics:
                    subprocess.run(
                        [
                            sys.executable,
                            str(source / "verify_object_graphics.py"),
                            str(a.object_graphics.resolve()),
                            str(work / "object-graphics-outputs"),
                        ],
                        check=True,
                    )


if __name__ == "__main__":
    main()
