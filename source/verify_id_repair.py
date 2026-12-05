"""Independent byte/resource-map validation of the cart/window repair fixture."""

from pathlib import Path
import struct
import hashlib
import sys

source, output = map(Path, sys.argv[1:])
original = (source / "bb_floma_cart4.iff").read_bytes()
window = (source / "bb_vinci_window2.iff").read_bytes()
fixed = (output / "cart-repaired.iff").read_bytes()
assert (
    hashlib.sha256(original).hexdigest()
    == "7459ee7fa5af377536e2b04c01fb7ef4e1afe289a07431c57a4d3c1872dea118"
)
assert (
    hashlib.sha256(window).hexdigest()
    == "a20522b1c04436eda01b319eee2815d20138565e1cab852bcb59845b0dbd0c47"
)
assert len(original) == len(fixed) == 235521
assert [i for i, (a, b) in enumerate(zip(original, fixed)) if a != b] == [460, 461, 462, 463]
assert struct.unpack_from("<I", original, 460)[0] == 0xF7D51E00
assert struct.unpack_from("<I", fixed, 460)[0] == 0x08AF579A
entries, p = {}, 64
while p < len(fixed):
    size, rid, flags = struct.unpack_from(">IHH", fixed, p + 4)
    assert 76 <= size <= len(fixed) - p
    key = fixed[p : p + 4], rid
    assert key not in entries
    entries[key] = p, flags, fixed[p + 12 : p + 76].split(b"\0")[0]
    p += size
start = entries[b"rsmp", 0][0]
assert struct.unpack_from(">I", fixed, 60)[0] == start
body = fixed[start + 76 :]
zero, version, magic, size, kinds = struct.unpack_from("<II4sII", body)
assert zero == version == 0 and magic == b"pmsr" and size == len(body) + 76
cursor, seen = 20, set()
for _ in range(kinds):
    kind = body[cursor : cursor + 4][::-1]
    (count,) = struct.unpack_from("<I", body, cursor + 4)
    cursor += 8
    for _ in range(count):
        offset, rid, flags = struct.unpack_from("<IHH", body, cursor)
        cursor += 8
        end = body.index(b"\0", cursor)
        label, cursor = body[cursor:end], end + 1
        cursor += cursor % 2
        key = kind, rid
        assert key not in seen and entries[key] == (offset, flags, label)
        seen.add(key)
assert cursor == len(body) and seen == entries.keys() - {(b"rsmp", 0)}
print(
    "PASS: independent Python parser verifies exactly four intended GUID bytes change; complete cart resource map remains valid; original hashes unchanged"
)
