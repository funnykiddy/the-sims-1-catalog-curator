"""Static checks for the standalone Windows executable; not an antivirus scan.

Usage: python verify_binary.py ../TheSims1CatalogCurator.exe
Requires pefile. Does not run the executable or submit it to any service.
"""

from pathlib import Path
import hashlib
import re
import sys
import pefile

exe = Path(sys.argv[1]).resolve()
pe = pefile.PE(str(exe))
assert pe.FILE_HEADER.Machine == 0x8664
assert pe.OPTIONAL_HEADER.Magic == 0x20B and pe.OPTIONAL_HEADER.Subsystem == 2
assert pe.OPTIONAL_HEADER.DllCharacteristics & 0x160 == 0x160  # ASLR, high entropy, NX
assert all(
    not (s.Characteristics & 0x80000000 and s.Characteristics & 0x20000000) for s in pe.sections
)
allowed = {
    "KERNEL32.DLL",
    "USER32.DLL",
    "GDI32.DLL",
    "OLE32.DLL",
    "SHELL32.DLL",
    "COMCTL32.DLL",
    "COMDLG32.DLL",
}
imports = {}
for d in pe.DIRECTORY_ENTRY_IMPORT:
    name = d.dll.decode().upper()
    assert name in allowed or name.startswith("API-MS-WIN-CRT-"), name
    imports[name] = [i.name.decode() if i.name else f"ordinal:{i.ordinal}" for i in d.imports]
functions = {n for names in imports.values() for n in names}
for name in functions:
    assert not re.match(
        r"(OpenProcess|WriteProcessMemory|CreateRemoteThread|VirtualAllocEx|SetWindowsHookEx|WinExec|CreateProcess|InternetOpen|WinHttpOpen|URLDownloadToFile|WSAStartup|connect)",
        name,
    ), name
manifest = None
for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
    if t.id == 24:
        entry = t.directory.entries[0].directory.entries[0].data.struct
        manifest = pe.get_data(entry.OffsetToData, entry.Size).decode("utf-8")
assert manifest and 'level="asInvoker"' in manifest and "Common-Controls" in manifest
assert ">PerMonitorV2</dpiAwareness>" in manifest and "\r" not in manifest
source = Path(__file__).resolve().parent
for p in list(source.glob("*.hpp")) + list(source.glob("app.cpp")):
    code = p.read_text(encoding="utf-8")
    assert not re.search(
        r"\b(VirtualProtect|VirtualAlloc(?:Ex)?|OpenProcess|WriteProcessMemory|CreateRemoteThread|LoadLibrary[AW]?|GetProcAddress|SetWindowsHookEx[AW]?|WinExec|CreateProcess[AW]?)\s*\(",
        code,
    ), p.name
    assert "SimCatSupport.dll" not in code and "MSVBVM60" not in code
assert pe.OPTIONAL_HEADER.DATA_DIRECTORY[4].Size == 0  # unsigned; do not imply certification
identity = (source / "version.h").read_text(encoding="utf-8")
expected_name = re.search(r'^#define CURATOR_NAME "([^"]+)"', identity, re.M).group(1)
expected_version = re.search(r'^#define CURATOR_VERSION "([^"]+)"', identity, re.M).group(1)
expected_date = re.search(r'^#define CURATOR_UPDATED_ISO "([^"]+)"', identity, re.M).group(1)
numbers = tuple(
    map(
        int,
        re.search(r"^#define CURATOR_VERSION_NUMBERS ([0-9, ]+)", identity, re.M)
        .group(1)
        .split(","),
    )
)
fixed = pe.VS_FIXEDFILEINFO[0]
assert (
    fixed.FileVersionMS >> 16,
    fixed.FileVersionMS & 0xFFFF,
    fixed.FileVersionLS >> 16,
    fixed.FileVersionLS & 0xFFFF,
) == numbers
assert (
    fixed.ProductVersionMS >> 16,
    fixed.ProductVersionMS & 0xFFFF,
    fixed.ProductVersionLS >> 16,
    fixed.ProductVersionLS & 0xFFFF,
) == numbers
assert fixed.FileFlags & 2  # VS_FF_PRERELEASE
assert '<assemblyIdentity version="' + ".".join(map(str, numbers)) + '"' in manifest
metadata = {}
for group in pe.FileInfo:
    for block in group:
        if block.Key == b"StringFileInfo":
            for table in block.StringTable:
                metadata.update({k.decode(): v.decode("utf-8") for k, v in table.entries.items()})
assert metadata["ProductName"] == expected_name and metadata["FileVersion"] == expected_version
assert metadata["ProductVersion"] == expected_version
assert metadata["CompanyName"] == "funnykiddy" and metadata["ReleaseDate"] == expected_date
assert (
    metadata["OriginalFilename"] == "TheSims1CatalogCurator.exe"
    and "AI-assisted" in metadata["Comments"]
)
print(
    "PASS: native AMD64 Windows GUI executable; ASLR/high-entropy/NX; no writable executable sections"
)
print("PASS: imports only Windows system libraries and the Windows Universal C Runtime")
print(
    "PASS: no original-program/runtime dependencies, custom process hooks, remote-process injection or networking imports found"
)
print("PASS: embedded manifest uses normal user privileges and native themed controls")
print(
    "PASS: executable identity/version/date agree with product constants; funnykiddy credit and AI-assisted coding metadata present"
)
if "VirtualProtect" in functions:
    print(
        "NOTE: VirtualProtect / VirtualQuery are imported by the linked compiler runtime; application source does not call them."
    )
print(
    "LIMIT: unsigned. Windows launch, GUI interaction and Microsoft Defender verdict are not verified by these checks."
)
print("SHA-256:", hashlib.sha256(exe.read_bytes()).hexdigest())
