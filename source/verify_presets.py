"""Independent resource-scope checks for disposable preset test outputs.

Usage: python verify_presets.py SEVEN_IFF_FIXTURE_FOLDER PRESET_OUTPUT_FOLDER
Reads fixtures and temporary test copies. Does not write files.
"""

from pathlib import Path
import hashlib
import struct
import sys
from verify_interactions import chunks, check_map, key, INPUTS


def main():
    fixtures, folder = map(Path, sys.argv[1:3])
    inputs = dict(INPUTS)
    inputs["SmallWoodTable1.iff"] = (
        "dcfc31163b00c3b422aa0fcfa18fcdbf3f422d1eb8b9bee1d6ed9d75965bcde5",
        16836,
    )
    for filename, (digest, primary) in inputs.items():
        original = (fixtures / filename).read_bytes()
        assert hashlib.sha256(original).hexdigest() == digest
        versions = [
            (folder / (filename + "." + mode + ".iff")).read_bytes()
            for mode in ("before", "preset", "after")
        ]
        resources = [
            [(h, b) for _, h, b in chunks(data)[0] if h[:4] != b"rsmp"] for data in versions
        ]
        for data in versions:
            check_map(data)
            assert chunks(data)[1] == chunks(original)[1] and data[:60] == original[:60]
        initial = next(b for _, h, b in chunks(original)[0] if key(h) == (b"OBJD", primary))
        for phase in (0, 1):
            before, after = resources[phase], resources[phase + 1]
            assert len(before) == len(after)
            for (h, b), (nh, nb) in zip(before, after):
                assert h == nh
                if key(h) != (b"OBJD", primary):
                    assert b == nb
                    continue
                expected = bytearray(b)
                if phase == 0:
                    function = struct.unpack_from("<H", b, 80)[0]
                    struct.pack_into("<H", expected, 80, (function & 0xFF00) | 32)
                    if len(b) >= 190:
                        old_mask = {
                            1: 143,
                            2: 159,
                            4: 159,
                            8: 159,
                            16: 143,
                            32: 159,
                            64: 255,
                            128: 143,
                        }.get(function & 255, 0 if not (function & 255) else 65535)
                        old = struct.unpack_from("<H", b, 188)[0]
                        struct.pack_into("<H", expected, 188, (old & ~(old_mask | 159)) | 1)
                else:
                    struct.pack_into("<H", expected, 78, struct.unpack_from("<H", b, 78)[0] ^ 4)
                assert nb == expected
                assert struct.unpack_from("<H", nb, 36)[0] == (
                    struct.unpack_from("<H", initial, 36)[0] ^ 1
                )
        assert (fixtures / filename).read_bytes() == original
        print(
            f"PASS: {filename}: independent parser confirms only chosen buy-mode words change, prior manual edits survive and later room edits work; every script/image/string/other object, trailer and map entry is preserved"
        )


if __name__ == "__main__":
    main()
