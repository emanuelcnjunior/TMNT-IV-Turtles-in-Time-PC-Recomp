"""Archive the validated retail stage with a root executable and POSIX paths."""
import hashlib
import json
import re
import sys
from pathlib import Path, PurePosixPath
from tempfile import NamedTemporaryFile
from zipfile import ZIP_DEFLATED, ZipFile

EXE = "TmntIvTurtlesInTimeSNESRecomp.exe"
CATALOG = "mods/preloaded/packages/tmnt.cheats/1.0.0/manifest.toml"
# RecompLauncher reads this at the top of the ZIP, next to the executable.
LAUNCHER = "recomplauncher.json"
REQUIRED = {
    EXE, CATALOG, "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll",
    "licenses/project.txt", "licenses/framework.txt", "licenses/THIRD_PARTY_ATTRIBUTION.md",
    "licenses/fonts-NOTICE.md", "licenses/images-NOTICE.md",
    "assets/fonts/LatoLatin-Regular.ttf", "assets/fonts/LatoLatin-Bold.ttf",
    "assets/fonts/NotoSansSymbols2-Regular.ttf", "assets/fonts/OpenMoji-black-glyf.ttf",
    "assets/img/brand_mark.tga", "assets/img/pad.tga", "assets/img/flags.png",
    "assets/img/verdict_ok.tga", "assets/img/verdict_bad.tga",
    "assets/img/verdict_none.tga", "assets/img/verdict_warn.tga",
}


def package(stage, version):
    if not re.fullmatch(r"[0-9]+[.][0-9]+[.][0-9]+(?:[.-][A-Za-z0-9.-]+)?", version):
        raise ValueError("Invalid version")
    seen = set()
    archive = stage.parent / f"TMNT-IV-Turtles-in-Time-PC-v{version}-windows-x86_64.zip"
    manifest = []
    entries = json.loads((stage / "manifest.json").read_text(encoding="utf-8-sig"))
    with NamedTemporaryFile(dir=stage.parent, delete=False) as temp:
        pending = Path(temp.name)
    try:
        with ZipFile(pending, "w", compression=ZIP_DEFLATED) as bundle:
            for entry in entries:
                name = entry["path"].replace("\\", "/")
                path = PurePosixPath(name)
                if (path.is_absolute() or ".." in path.parts or ":" in name or
                        path.as_posix() != name or name.casefold() in seen):
                    raise ValueError(f"Unsafe or duplicate path: {name}")
                seen.add(name.casefold())
                if name in {"assets/img/boxart.tga", "licenses/BOXART_SOURCE.txt"}:
                    continue
                notice = (path.parent == PurePosixPath("licenses") and
                          path.suffix.lower() in {"", ".md", ".txt", ".rst", ".html", ".rtf", ".license", ".zlib", ".mit", ".apache"} and
                          re.search(r"license|copying|ofl|notice|attribution", path.name, re.I))
                if name not in REQUIRED and not notice and not re.fullmatch(r"[\w.-]+\.dll", name):
                    raise ValueError(f"Unexpected release file: {name}")
                source = (stage / name).resolve()
                if not source.is_relative_to(stage.resolve()):
                    raise ValueError(f"File outside stage: {name}")
                data = source.read_bytes()
                if name == CATALOG:
                    original = Path(__file__).resolve().parents[1] / CATALOG
                    if data.replace(b"\r\n", b"\n") != original.read_bytes().replace(b"\r\n", b"\n"):
                        raise ValueError("Stale cheat catalog")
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
            launcher = (Path(__file__).resolve().parents[1] / LAUNCHER).read_bytes()
            json.loads(launcher)
            bundle.writestr(LAUNCHER, launcher)
            manifest.append(dict(path=LAUNCHER, bytes=len(launcher),
                                 sha256=hashlib.sha256(launcher).hexdigest()))
            if missing := REQUIRED.difference(bundle.namelist()):
                raise ValueError(f"Missing release files: {sorted(missing)}")
            bundle.writestr("manifest.json", json.dumps(manifest, indent=2))
        pending.replace(archive)
    finally:
        pending.unlink(missing_ok=True)
    checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
    Path(str(archive) + ".sha256").write_text(f"{checksum}  {archive.name}\n", encoding="ascii", newline="\n")
    print(archive)


if __name__ == "__main__":
    package(Path(sys.argv[1]), sys.argv[2])
