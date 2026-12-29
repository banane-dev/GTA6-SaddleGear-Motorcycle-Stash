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
