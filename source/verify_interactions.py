"""Independent checks of interaction-editor fixture outputs. Writes no files.

Usage: python verify_interactions.py FIXTURE_FOLDER VERIFY_INTERACTIONS_OUTPUT_DIR
No application code is imported. Uses an independent Python TTAB bit decoder.
"""

from pathlib import Path
import hashlib
import struct
import sys

INPUTS = {
    "jack.iff": ("0a8c5859cdd11d8607e314973197f2871ddc6deb264acd5599364e43725a85b9", 16811),
    "hsbedtimebed.iff": ("bb1f1f1a448a23eb4ecd1d3c6f910d011e916225564af7a5b3fcd8416d69fe98", 16816),
    "8DSsmldungeonstairs.iff": (
        "3c7882e7288c1c23b4cb559963e2ef0d0bcc154f7e660baf89f8686cdec6fd64",
        16808,
    ),
    "ShotGun1.iff": ("339b3821bf29e436018b3ae0a9f9f46fce4048e8cd356deffcfb12cd9aa263e1", 16807),
    "bb_aircraftpainting1.iff": (
        "a987088c39a2a7209734af86662b5d59600a7b8c1972879d4d4fb7a0625a31ef",
        16827,
    ),
    "bb_aircraftpainting2.iff": (
        "418bc5565500066245bbce299d46484c22ace55da48377ae9bf05daf79dd9028",
        16827,
    ),
}


def chunks(data):
    assert len(data) >= 64 and data[:12] == b"IFF FILE 2.5"
    result, p = [], 64
    while len(data) - p >= 76:
        size = struct.unpack_from(">I", data, p + 4)[0]
        assert 76 <= size <= len(data) - p
        result.append((p, data[p : p + 76], data[p + 76 : p + size]))
        p += size
    assert data[p:] in (b"", b"\xa3")
    return result, data[p:]


def key(header):
    return header[:4], struct.unpack_from(">H", header, 8)[0]


def check_map(data):
    entries, _ = chunks(data)
    active = {key(h): (p, h) for p, h, _ in entries if h[:4] not in (b"XXXX", b"rsmp")}
    maps = [(p, b) for p, h, b in entries if h[:4] == b"rsmp"]
    assert len(maps) == 1
    start, body = maps[0]
    assert struct.unpack_from(">I", data, 60)[0] == start
    reserved, version, magic, size, kinds = struct.unpack_from("<II4sII", body)
    assert reserved == version == 0 and magic == b"pmsr" and size == len(body) + 76
    seen, p = set(), 20
    for _ in range(kinds):
        kind, count = body[p : p + 4][::-1], struct.unpack_from("<I", body, p + 4)[0]
        p += 8
        for _ in range(count):
            offset, identifier, flags = struct.unpack_from("<IHH", body, p)
            p += 8
            end = body.index(b"\0", p)
            label, p = body[p:end], end + 1
            p += p % 2
            k = kind, identifier
            assert k not in seen
            seen.add(k)
            actual, header = active[k]
            assert offset == actual and flags == struct.unpack_from(">H", header, 10)[0]
            assert label == header[12:].split(b"\0", 1)[0]
    assert p == len(body) and seen == active.keys()


def strings(data):
    fmt, count = struct.unpack_from("<hH", data)
    assert fmt == -3  # All supplied interaction-name fixtures use this format.
    p, records = 4, []
    for _ in range(count):
        language, p = data[p], p + 1
        end = data.index(b"\0", p)
        value, p = data[p:end], end + 1
        end = data.index(b"\0", p)
        comment, p = data[p:end], end + 1
        records.append((language, value, comment))
    return fmt, records, data[p:]


def table(data):
    count, version = struct.unpack_from("<HH", data)
    assert count and 4 <= version <= 9
    encoded = version == 9 and data[4] == 1
    prefix = 5 if version == 9 else 4
    bits = "".join(f"{byte:08b}" for byte in data)
    cursor, fields = prefix * 8, {}

    def read(label, width):
        nonlocal cursor
        start = cursor
        if encoded:
            present = bits[cursor] == "1"
            cursor += 1
            value = 0
            if present:
                code = int(bits[cursor : cursor + 2], 2)
                cursor += 2
                size = ((5, 8, 13, 16) if width == 16 else (6, 11, 21, 32))[code]
                value = int(bits[cursor : cursor + size], 2)
                cursor += size
                if value & (1 << (size - 1)):
                    value -= 1 << size
                value &= (1 << width) - 1
        else:
            value = int.from_bytes(data[cursor // 8 : (cursor + width) // 8], "little")
            cursor += width
        fields[label] = value, bits[start:cursor]
        return value

    for entry in range(count):
        read((entry, "action"), 16)
        read((entry, "test"), 16)
        motives = read((entry, "count"), 32)
        read((entry, "flags"), 32)
        read((entry, "string"), 32)
        if version > 6:
            read((entry, "attenuation"), 32)
        for name in ("float", "autonomy", "joining"):
            read((entry, name), 32)
        for motive in range(motives):
            if version > 6:
                read((entry, "minimum", motive), 16)
            read((entry, "delta", motive), 16)
            if version > 6:
                read((entry, "personality", motive), 16)
    return data[:prefix], fields, data[(cursor + 7) // 8 :]


def main():
    fixtures, outputs = map(Path, sys.argv[1:3])
    for filename, (digest, primary) in INPUTS.items():
        path = fixtures / filename
        original = path.read_bytes()
        assert hashlib.sha256(original).hexdigest() == digest
        entries, trailer = chunks(original)
        before = [(h, b) for _, h, b in entries if h[:4] != b"rsmp"]
        objd = next(b for h, b in before if key(h) == (b"OBJD", primary))
        identifier = struct.unpack_from("<H", objd, 14)[0]
        for mode in ("interactions", "combined"):
            output = (outputs / (filename + "." + mode + ".iff")).read_bytes()
            after = [(h, b) for _, h, b in chunks(output)[0] if h[:4] != b"rsmp"]
            assert (
                original[:60] == output[:60]
                and trailer == chunks(output)[1]
                and len(before) == len(after)
            )
            changed = 0
            for (h, b), (nh, nb) in zip(before, after):
                assert h[:4] + h[8:] == nh[:4] + nh[8:]
                if key(h) == (b"TTAB", identifier):
                    prefix, old, tail = table(b)
                    next_prefix, new, next_tail = table(nb)
                    assert prefix == next_prefix and tail == next_tail and old.keys() == new.keys()
                    expected = {
                        (0, "flags"): old[(0, "flags")][0] ^ 0x40,
                        (0, "autonomy"): 51,
                        (0, "minimum", 15): 3,
                        (0, "delta", 15): 37,
                        (0, "personality", 15): 7,
                    }
                    for field, (value, encoding) in old.items():
                        assert new[field][0] == expected.get(field, value), (filename, field)
                        if new[field][0] == value:
                            assert new[field][1] == encoding, (filename, field, "encoding changed")
                    changed += 1
                elif key(h) == (b"TTAs", identifier):
                    fmt, old, tail = strings(b)
                    next_fmt, new, next_tail = strings(nb)
                    assert (fmt, tail) == (next_fmt, next_tail) and len(old) == len(new)
                    table_body = next(
                        body for header, body in before if key(header) == (b"TTAB", identifier)
                    )
                    index = table(table_body)[1][(0, "string")][0]
                    selected = [i for i, record in enumerate(old) if (record[0] or 1) == 1][index]
                    for i, record in enumerate(old):
                        expected = (
                            (record[0], b"Interaction test", record[2]) if i == selected else record
                        )
                        assert new[i] == expected
                    changed += 1
                elif mode == "combined" and key(h) == (b"OBJD", primary):
                    expected = bytearray(b)
                    struct.pack_into("<H", expected, 36, struct.unpack_from("<H", b, 36)[0] ^ 1)
                    assert nb == expected
                    changed += 1
                else:
                    assert (h, b) == (nh, nb), (filename, key(h))
            assert changed == (3 if mode == "combined" else 2)
            check_map(output)
        assert path.read_bytes() == original
        print(
            f"PASS: {filename}: independent TTAB decoding, exact untouched field encodings/resources, translations/comments/tails and resource-map checks; combined catalog edit verified"
        )
    wood = (fixtures / "SmallWoodTable1.iff").read_bytes()
    assert (
        hashlib.sha256(wood).hexdigest()
        == "dcfc31163b00c3b422aa0fcfa18fcdbf3f422d1eb8b9bee1d6ed9d75965bcde5"
    )


if __name__ == "__main__":
    main()
