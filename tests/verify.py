"""Extra offline checks for the x64 ASI and release archive. Requires pefile."""
from hashlib import sha256
from pathlib import Path
import re
import struct
from zipfile import ZipFile

import pefile

if not __debug__:
    raise RuntimeError("Run these checks without Python optimization")

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"
BUILD = ROOT / "build"
DIST = ROOT / "dist"
BINARY = "SaddleGear.asi"
ARCHIVE = "SaddleGear-1.0.1-VODKA.zip"
LOCALES = "ar bn de en es fr hi id it ja ko pl pt ru tr ur zh zh-tw".split()


def source(name):
    return (SRC / name).read_text(encoding="utf-8")


def check_plugin():
    content = (DIST / BINARY).read_bytes()
    for path in (BUILD / BINARY, BUILD / "test" / BINARY, DIST / "mods" / BINARY):
        assert path.read_bytes() == content, path
    plugin = pefile.PE(data=content)
    assert plugin.FILE_HEADER.Machine == 0x8664
    assert plugin.FILE_HEADER.Characteristics & 0x2000
    assert plugin.OPTIONAL_HEADER.DllCharacteristics & 0x4140 == 0x4140
    imports = {entry.dll.lower() for entry in plugin.DIRECTORY_ENTRY_IMPORT}
    assert b"vicehook.dll" in imports and imports <= {b"kernel32.dll", b"user32.dll", b"vicehook.dll"}, imports
    info = plugin.VS_FIXEDFILEINFO[0]
    assert info.FileVersionMS == info.ProductVersionMS == 0x10000
    assert info.FileVersionLS == info.ProductVersionLS == 0x10000
    version = plugin.FileInfo[0][0].StringTable[0].entries
    assert version[b"ProductName"] == b"SaddleGear"
    assert version[b"OriginalFilename"] == BINARY.encode()
    assert version[b"FileVersion"] == version[b"ProductVersion"] == b"1.0.1"
    assert (SRC / "SaddleGear.ini").read_bytes() in content
    assert (ROOT / "NOTICES.txt").read_bytes() in content
    assert (ROOT / "BIKESTASH-LICENSES.txt").read_bytes() in content
    assert b"Copyright (c) 2026 matstar862" in content and b"Tsuda Kageyu" in content
    assert b"AutoStashReserveBikeV1" in content
    print("x64 ASI, version, system imports, embedded notices and tested binary OK.")

    # The test loader exposes only a small, simulated subset of ViceHook.
    host = pefile.PE(str(BUILD / "test/ViceHook.dll"))
    exports = {symbol.name.decode() for symbol in host.DIRECTORY_ENTRY_EXPORT.symbols}
    required = set(re.findall(r'bind\("(\w+)"', source("vice.hpp")))
    assert len(required) == 12 and required <= exports
    assert all(name.encode() + b"\0" in content for name in required)
    code = "\n".join(source(f.name) for f in SRC.iterdir() if f.suffix in (".h", ".cpp", ".hpp"))
    used = {int(s, 16) for s in re.findall(r"0x[0-9A-Fa-f]{16}\b", code)}
    ids = {int(s, 16) for s in re.findall(r"^\s+(0x[0-9A-Fa-f]{16}),", source("required.inc"), re.M)}
    optional = {0x3B4847F6025E2FB2, 0x1D895AB517F1AF41, 0xC2AFEF69CD5E1C47,
                0xE14D40F7F7B2B95D, 0x60C53ABAFCC11B47}
    assert len(ids) == 66 and ids.isdisjoint(optional)
    assert {0x54F86920946442C7, 0x7145869C1D7EF209, 0x6B68FAC1EAB5C3AD, 0x485347F7F7732E64} <= ids
    assert all(struct.pack("<Q", n) in content for n in ids | optional)
    # The first bag must use game audio. No extra wardrobe action or separate menu.
    manual_audio = {0x75974C32670BA685, 0x89AAC13D88289B4E, 0x8CEF1452C8BFAFA2,
                    0xEA8BDD2E7DA931BA, 0x8EC3AB43B3C128B2, 0x06400395719392FD}
    assert manual_audio.isdisjoint(used | ids)
    assert all(struct.pack("<Q", n) not in content for n in manual_audio)
    assert not re.search(r"clothes::|kButtonY|kButtonA|setOpen\(", code)
    assert code.count("MH_CreateHook(") == 3
    assert "syncItems();" in code and "badges::rider::install();" in code
    assert "badges::card::install();" in code and b"Map: motorcycle stash value integration active." in content
    models = re.findall(r'\{(0x[A-F0-9]{16}),"(\w+)"', source("fit.hpp"))
    assert len({k for k, _ in models}) == len({n for _, n in models}) == len(models) == 19
    print("12 mock loader bindings, 66 required and 5 optional IDs, 19 distinct profiles OK.")


def check_release():
    expected = {
        BINARY: BUILD / BINARY,
        "SaddleGear.ini": SRC / "SaddleGear.ini",
        "INSTALL.txt": ROOT / "docs/INSTALL.txt",
        "NOTICES.txt": ROOT / "NOTICES.txt",
        "BIKESTASH-LICENSES.txt": ROOT / "BIKESTASH-LICENSES.txt",
        "MINHOOK-LICENSE.txt": ROOT / "vendor/minhook/LICENSE.txt",
    }
    for code in LOCALES:
        expected[f"Localization/SaddleGear/{code}.ini"] = ROOT / "locales" / (code + ".ini")
    with ZipFile(DIST / ARCHIVE) as archive:
        assert sorted(archive.namelist()) == sorted(expected)
        assert archive.testzip() is None
        for name, path in expected.items():
            assert archive.read(name) == path.read_bytes(), name
    sums = (DIST / "SHA256SUMS.txt").read_text(encoding="ascii").splitlines()
    assert sums == [sha256((DIST / f).read_bytes()).hexdigest() + "  " + f for f in (ARCHIVE, BINARY)]
    print("24 ZIP entries, CRCs, file bytes and both release hashes OK.")


if __name__ == "__main__":
    check_plugin()
    check_release()
