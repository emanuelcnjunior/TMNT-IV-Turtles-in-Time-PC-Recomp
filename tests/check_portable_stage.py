"""ROM-free test of the real catalog generator and portable packager."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import tomllib
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "scripts"))
from package_windows import CATALOG, LAUNCHER, REQUIRED, package


def record(name, data):
    return dict(path=name.replace("/", "\\"), bytes=len(data),
                sha256=hashlib.sha256(data).hexdigest())


with tempfile.TemporaryDirectory(prefix="TMNT & ação ") as tmp:
    root = Path(tmp)
    for name in ("config/tmnt-usa.cht", "rom_identity.txt", "tools/generate_cheats.py"):
        (root / name).parent.mkdir(exist_ok=True)
        shutil.copyfile(ROOT / name, root / name)
    (root / "src").mkdir()
    subprocess.run([sys.executable, "-X", "utf8", root / "tools/generate_cheats.py"], check=True)
    for name in (CATALOG, "src/cheat_catalog.inc"):
        assert (root / name).read_text("utf8") == (ROOT / name).read_text("utf8"), name
    catalog = tomllib.loads((root / CATALOG).read_text("utf8"))
    assert len(catalog["feature"]) == 55
    assert all(f["default_enabled"] is False for f in catalog["feature"])
    stage = root / "stage"
    entries = []
    for name in sorted(REQUIRED | {"assets/img/boxart.tga", "licenses/BOXART_SOURCE.txt"}):
        path = stage / name
        path.parent.mkdir(parents=True, exist_ok=True)
        data = (ROOT / name).read_bytes() if name == CATALOG else b"fixture"
        path.write_bytes(data)
        entries.append(record(name, data))
    version = (ROOT / "VERSION").read_text().strip()
    manifest = stage / "manifest.json"
    manifest.write_text(json.dumps(entries), "utf-8-sig")
    package(stage, version)
    archive, = root.glob("*.zip")
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    assert Path(str(archive) + ".sha256").read_bytes() == f"{digest}  {archive.name}\n".encode()
    with ZipFile(archive) as bundle:
        assert set(bundle.namelist()) == REQUIRED | {LAUNCHER, "manifest.json"}
        assert bundle.read(LAUNCHER) == (ROOT / LAUNCHER).read_bytes()
        bundle.extractall(root / "clean")
        for name in REQUIRED:
            assert (root / "clean" / name).read_bytes() == (stage / name).read_bytes()

    def reject(items, reason):
        manifest.write_text(json.dumps(items), "utf8")
        try:
            package(stage, version)
        except ValueError as exc:
            assert reason in str(exc), exc
        else:
            raise AssertionError(reason)
        assert hashlib.sha256(archive.read_bytes()).hexdigest() == digest

    reject(entries[1:], "Missing release files")
    reject([e for e in entries if e["path"] != CATALOG.replace("/", "\\")], "Missing release files")
    reject(entries + entries[:1], "duplicate")
    reject(entries + [record("assets/img/../../secret.dll", b"")], "Unsafe")
    for name in ("rom.sfc", "config.ini", "assets/img/.env", "assets/fonts/test.pdb"):
        reject(entries + [record(name, b"")], "Unexpected")
    reject([dict(entries[0], bytes=0)] + entries[1:], "Stage changed")
    (stage / CATALOG).write_bytes(b"stale")
    reject(entries, "Stale cheat catalog")
print("PASS: 55 default-off cheats, generated native table, ZIP integrity and exclusions")
