"""Stage an explicit set of SaddleGear files and verify both download formats."""
from hashlib import sha256
from pathlib import Path
from shutil import copyfile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from catalogs import LANGUAGES, ROOT

DIST = ROOT / "dist"
BINARY = "SaddleGear.asi"
ARCHIVE = "SaddleGear-1.0.1-VODKA.zip"


def manifest():
    files = {
        BINARY: ROOT / "build" / BINARY,
        "SaddleGear.ini": ROOT / "src/SaddleGear.ini",
        "INSTALL.txt": ROOT / "docs/INSTALL.txt",
        "NOTICES.txt": ROOT / "NOTICES.txt",
        "BIKESTASH-LICENSES.txt": ROOT / "BIKESTASH-LICENSES.txt",
        "MINHOOK-LICENSE.txt": ROOT / "vendor/minhook/LICENSE.txt",
    }
    for code in LANGUAGES:
        files[f"Localization/SaddleGear/{code}.ini"] = ROOT / "locales" / (code + ".ini")
    return files


def package():
    files = manifest()
    binary = files[BINARY].read_bytes()
    if binary != (ROOT / "build/test" / BINARY).read_bytes():
        raise ValueError("The plugin differs from the one used in the loader test")
    if files["NOTICES.txt"].read_bytes() not in binary:
        raise ValueError("Embedded notices are missing")
    for name in ("BIKESTASH-LICENSES.txt", "MINHOOK-LICENSE.txt"):
        if files[name].read_text(encoding="utf-8-sig").strip() not in files["NOTICES.txt"].read_text(encoding="utf-8"):
            raise ValueError(f"Missing credit in NOTICES.txt for {name}")

    DIST.mkdir(exist_ok=True)
    with ZipFile(DIST / ARCHIVE, "w") as archive:
        for name, path in files.items():
            dest = DIST / ("mods" if name.endswith((".asi", ".ini")) else "") / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            copyfile(path, dest)
            entry = ZipInfo(name)  # fixed timestamp, no local file metadata
            entry.compress_type = ZIP_DEFLATED
            archive.writestr(entry, dest.read_bytes())
    copyfile(DIST / "mods" / BINARY, DIST / BINARY)
    with ZipFile(DIST / ARCHIVE) as archive:
        if sorted(archive.namelist()) != sorted(files) or archive.testzip() is not None:
            raise ValueError("Unexpected ZIP contents or CRC error")
        for name, path in files.items():
            if archive.read(name) != path.read_bytes():
                raise ValueError(f"Archived file differs from source: {name}")
        if archive.read(BINARY) != (DIST / BINARY).read_bytes():
            raise ValueError("Standalone ASI differs from ZIP")
    sums = "".join(f"{sha256((DIST / name).read_bytes()).hexdigest()}  {name}\n"
                   for name in (ARCHIVE, BINARY))
    (DIST / "SHA256SUMS.txt").write_bytes(sums.encode("ascii"))
    print(f"Verified all {len(files)} ZIP entries and the standalone ASI.")
    print(sums, end="")


if __name__ == "__main__":
    package()
