"""Run the test loader in a clean, disposable directory under build."""
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
with tempfile.TemporaryDirectory(dir=BUILD) as folder:
    run = Path(folder)
    for name in ("load.exe", "ViceHook.dll", "SaddleGear.asi"):
        shutil.copyfile(BUILD / "test" / name, run / name)
    ini = run / "SaddleGear.ini"
    subprocess.run([run / "load.exe"], cwd=run, check=True)
    if ini.read_bytes() != (ROOT / "src/SaddleGear.ini").read_bytes():
        raise ValueError("The standalone ASI did not create the bundled default INI")
    custom = (b"[SaddleGear]\r\nStashSize=10\r\nAutoPack=0\r\nPackDelayMs=3000\r\n"
              b"RemoveEmptyBags=1\r\nShowBags=0\r\nItemsWheel=0\r\nShowBagIcons=0\r\n"
              b"ShowStashValue=0\r\nKeepParked=0\r\n; Preserve my changes.\r\n")
    ini.write_bytes(custom)
    subprocess.run([run / "load.exe", "--configured"], cwd=run, check=True)
    if ini.read_bytes() != custom:
        raise ValueError("The ASI overwrote an existing custom INI")
    plugins = run / "plugins"
    plugins.mkdir()
    shutil.copyfile(run / "SaddleGear.asi", plugins / "SaddleGear.asi")
    (plugins / "SaddleGear.ini").write_bytes(custom)
    original = (ROOT / "src/SaddleGear.ini").read_bytes()
    ini.write_bytes(original)
    subprocess.run([run / "load.exe", "--plugins"], cwd=run, check=True)
    if ini.read_bytes()!=original or (plugins / "SaddleGear.ini").read_bytes()!=custom:
        raise ValueError("The ASI overwrote settings in a split loader layout")
    # A clean journal is compacted to a common header when the ASI opens it.
    # Use distinct harmless comment lines to see which copy the ASI selected.
    old, local = run / "SaddleGear.bags", plugins / "SaddleGear.bags"
    old_marker = b"SaddleGear: old test journal\r\n"
    new_marker = b"SaddleGear: new test journal\r\n"
    old.write_bytes(old_marker)
    subprocess.run([run / "load.exe", "--plugins"], cwd=run, check=True, capture_output=True)
    if not old.read_bytes().startswith(b"SaddleGear: Keep this file") or local.exists():
        raise ValueError("The existing provider-side journal was not reused")
    old.write_bytes(old_marker)
    local.write_bytes(new_marker)
    subprocess.run([run / "load.exe", "--plugins"], cwd=run, check=True, capture_output=True)
    if old.read_bytes()!=old_marker or local.read_bytes()!=new_marker:
        raise ValueError("Conflicting journals must both be left intact")
    old.rename(run / "old-test-backup.bags")
    subprocess.run([run / "load.exe", "--plugins"], cwd=run, check=True, capture_output=True)
    if not local.read_bytes().startswith(b"SaddleGear: Keep this file") or old.exists():
        raise ValueError("The plugin-local journal was not reused")
    print("Release ASI: provider-side, conflicting and plugin-local journals passed.")
