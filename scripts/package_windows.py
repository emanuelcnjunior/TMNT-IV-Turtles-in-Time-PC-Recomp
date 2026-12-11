"""Archive the validated retail stage with a root executable and POSIX paths."""
import hashlib
import json
import sys
from pathlib import Path
from tempfile import NamedTemporaryFile
from zipfile import ZIP_DEFLATED, ZipFile

EXE = "TmntIvTurtlesInTimeSNESRecomp.exe"


def package(stage, version):
    archive = stage.parent / f"TMNT-IV-Turtles-in-Time-PC-v{version}-windows-x86_64.zip"
    manifest = []
    entries = json.loads((stage / "manifest.json").read_text(encoding="utf-8-sig"))
    with NamedTemporaryFile(dir=stage.parent, delete=False) as temp:
        pending = Path(temp.name)
    try:
        with ZipFile(pending, "w", compression=ZIP_DEFLATED) as bundle:
            for entry in entries:
                name = Path(entry["path"]).as_posix()
                if name in {"assets/img/boxart.tga", "licenses/BOXART_SOURCE.txt"}:
                    continue
                allowed = (name == EXE or ("/" not in name and name.endswith(".dll"))
                           or name.startswith(("assets/fonts/", "assets/img/", "licenses/"))
                           or name == "mods/preloaded/packages/tmnt.cheats/1.0.0/manifest.toml")
                if not allowed or Path(name).suffix.lower() in {".py", ".h", ".c", ".cpp", ".pdb", ".rom", ".sfc", ".smc"}:
                    raise ValueError(f"Unexpected release file: {name}")
                data = (stage / name).read_bytes()
                # Diagnostics from compilers and bundled libraries may embed
                # the build user's home even when filenames in the ZIP are clean.
                lowered = data.lower()
                for marker in ("\\users\\", "/users/", "/home/"):
                    if any(marker.encode(enc) in lowered for enc in ("ascii", "utf-16-le")):
                        raise ValueError(f"Private user path in {name}")
                digest = hashlib.sha256(data).hexdigest()
                if digest != entry["sha256"].lower() or len(data) != entry["bytes"]:
                    raise ValueError(f"Stage changed during packaging: {name}")
                bundle.writestr(name, data)
                manifest.append(dict(path=name, bytes=len(data), sha256=digest))
            if EXE not in bundle.namelist():
                raise ValueError("Missing root executable")
            bundle.writestr("manifest.json", json.dumps(manifest, indent=2))
        pending.replace(archive)
    finally:
        pending.unlink(missing_ok=True)
    checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
    Path(str(archive) + ".sha256").write_text(f"{checksum}  {archive.name}\n", encoding="ascii")
    print(archive)


if __name__ == "__main__":
    package(Path(sys.argv[1]), sys.argv[2])
