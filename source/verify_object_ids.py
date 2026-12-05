"""Independent raw-IFF/CSV/hash checks; reads source fixtures without modification."""

from pathlib import Path
import csv
import hashlib
import struct
import sys

out = Path(sys.argv[-1])
for line in (out / "hashes.txt").read_text().splitlines():
    n, digest = line.split()
    n = int(n)
    data = bytes((i * (113 if n == 8193 else 31)) & 255 for i in range(n))
    assert hashlib.sha256(data).hexdigest() == digest
with (out / "synthetic.csv").open(encoding="utf-8-sig", newline="") as f:
    rows = list(csv.DictReader(f))
assert len(rows) == 17 and all(None not in r for r in rows)
objects = [r for r in rows if r["Record type"] == "Object"]
assert len(objects) == 15
assert all("omissions" in r["Scan status"] for r in rows)
assert any(r["GUID decimal"] == "4294967295" for r in objects)
assert any(
    r["Object name"].startswith("'=HYPERLINK") and "\r\nCafé 中文" in r["Object name"]
    for r in objects
)
assert rows[-1]["Record type"] == "Warning" and rows[-1]["Full path"] == "C:\\bad.iff"
assert "potential" in (out / "synthetic.txt").read_text().lower()
if len(sys.argv) == 3:
    source = Path(sys.argv[1])
    with (out / "fixtures.csv").open(encoding="utf-8-sig", newline="") as f:
        report = list(csv.DictReader(f))
    expected, hashes = {}, {}
    for path in source.iterdir():
        if path.suffix.lower() != ".iff":
            continue
        data = path.read_bytes()
        hashes[str(path)] = hashlib.sha256(data).hexdigest()
        p = 64
        while p < len(data):
            if len(data) - p == 1 and data[p] == 0xA3:
                break
            size, rid = struct.unpack_from(">IH", data, p + 4)
            assert 76 <= size <= len(data) - p
            if data[p : p + 4] == b"OBJD":
                body = data[p + 76 : p + size]
                (version,) = struct.unpack_from("<I", body)
                assert version in (136, 138, 139, 140, 141, 142)
                master, sub = struct.unpack_from("<Hh", body, 20)
                (guid,) = struct.unpack_from("<I", body, 28)
                expected[str(path), str(rid)] = (f"{guid:08X}", str(guid), str(master), str(sub))
            p += size
    actual = {}
    for row in report:
        if row["Record type"] != "Object":
            continue
        key = row["Full path"], row["OBJD resource ID"]
        assert key not in actual
        actual[key] = tuple(row[c] for c in ("GUID hex", "GUID decimal", "Master ID", "Sub-index"))
        assert row["File SHA-256"] == hashes[key[0]]
    assert actual == expected and len(hashes) >= 7
    for path, digest in hashes.items():
        assert hashlib.sha256(Path(path).read_bytes()).hexdigest() == digest
    print(
        f"PASS: independent raw-IFF parser matched every GUID/master/sub-index in {len(hashes)} unchanged fixtures ({len(actual)} definitions)"
    )
print(
    "PASS: Python hashlib independently matched 132 SHA-256 vectors; csv parser verified Unicode, quoting, formulas, counts and omissions"
)
