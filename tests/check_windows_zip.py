"""Validate the actual Windows ZIP, then probe its executable after extraction."""
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import sys
import tempfile
from zipfile import ZipFile

archive = Path(sys.argv[1])
rom = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None
checksum = Path(str(archive) + ".sha256").read_text().split()[0].lower()
assert hashlib.sha256(archive.read_bytes()).hexdigest() == checksum
exe = "TmntIvTurtlesInTimeSNESRecomp.exe"
with tempfile.TemporaryDirectory(prefix="TMNT [teste] ação ") as directory, ZipFile(archive) as bundle:
    names = bundle.namelist()
    assert len(set(names)) == len(names)
    manifest = json.loads(bundle.read("manifest.json"))
    assert set(names) == {item["path"] for item in manifest} | {"manifest.json"}
    assert {exe, "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll",
            "assets/fonts/LatoLatin-Regular.ttf", "assets/img/pad.tga",
            "mods/preloaded/packages/tmnt.cheats/1.0.0/manifest.toml"} <= set(names)
    catalog = "mods/preloaded/packages/tmnt.cheats/1.0.0/manifest.toml"
    expected = Path(__file__).resolve().parents[1] / catalog
    assert bundle.read(catalog).replace(b"\r\n", b"\n") == expected.read_bytes().replace(b"\r\n", b"\n")
    launcher = Path(__file__).resolve().parents[1] / "recomplauncher.json"
    assert bundle.read("recomplauncher.json") == launcher.read_bytes()
    for item in manifest:
        path = PurePosixPath(item["path"])
        assert not path.is_absolute() and ".." not in path.parts and ":" not in str(path)
        assert path.suffix.lower() not in {".rom", ".sfc", ".smc", ".srm", ".state", ".pdb", ".py", ".c", ".h", ".obj"}
        assert path.name not in {"rom.cfg", "config.ini", "keybinds.ini", "boxart.tga"}
        data = bundle.read(item["path"])
        assert len(data) == item["bytes"] and hashlib.sha256(data).hexdigest() == item["sha256"]
    root = Path(directory)
    bundle.extractall(root)
    if os.name == "nt":
        profile = root / "test-profile"
        profile.mkdir()
        env = {**os.environ, "LOCALAPPDATA": str(profile)}
        env.pop("RECOMPLAUNCHER_DATA", None)
        managed = root / "profile ação"
        def prepare(*args, code, message, folder=managed, install=root):
            result = subprocess.run([install / exe, "--prepare", *args], cwd=install,
                                    env={**env, "RECOMPLAUNCHER_DATA": str(folder)},
                                    capture_output=True, timeout=30)
            assert result.returncode == code and message in result.stdout, result.returncode

        invalid = root / "invalid.sfc"
        invalid.write_bytes(bytes(1048576))
        prepare(code=1, message=b"wrong-input game")
        prepare("--game", invalid, code=2, message=b"wrong-input game")
        prepare("--game=" + str(invalid), code=2, message=b"wrong-input game")
        prepare("--game=", code=1, message=b"Usage:")
        prepare(code=1, message=b"Cannot create", folder=invalid / "blocked")
        prepare(code=1, message=b"too long", folder=root / ("a" * 200))
        assert not list(managed.glob("*.sfc"))
        assert not (managed / "saves").exists()
        for option in ("--validate-rom", "--import-rom"):
            assert subprocess.run([root / exe, option, invalid], cwd=root, env=env).returncode == 2
        if rom:
            subprocess.run([root / exe, "--validate-rom", rom], cwd=root, env=env, check=True)
            subprocess.run([root / exe, "--import-rom", rom], cwd=root, env=env, check=True)
            prepare("--game=" + str(rom), code=0, message=b"Ready to play")
            copy, = managed.glob("*.sfc")
            assert copy.read_bytes() == rom.read_bytes()
            data_dir = profile / "TMNTIVRecomp"
            imported, = data_dir.glob("*.sfc")
            assert imported.read_bytes() == rom.read_bytes()
            save = data_dir / "saves" / "preservation.state"
            config = data_dir / "config.ini"
            save.write_bytes(b"existing synthetic save")
            config.write_text("[Graphics]\nFullscreen=0\n", encoding="ascii")
            updated = root / "new program folder"
            bundle.extractall(updated)
            for key in ("config.ini", "keybinds.ini", "saves/demo.state", "mods/demo.txt"):
                path = managed / key
                path.parent.mkdir(exist_ok=True)
                path.write_bytes(b"preserve")
            prepare(code=0, message=b"Already set up", install=updated)
            copy.write_bytes(b"corrupt")
            prepare("--game", invalid, code=2, message=b"wrong-input game", install=updated)
            assert copy.read_bytes() == b"corrupt"
            prepare("--game", rom, code=0, message=b"Ready to play", install=updated)
            assert copy.read_bytes() == rom.read_bytes()
            for key in ("config.ini", "keybinds.ini", "saves/demo.state", "mods/demo.txt"):
                assert (managed / key).read_bytes() == b"preserve"
            subprocess.run([updated / exe, "--validate-rom", imported], cwd=updated, env=env, check=True)
            assert config.read_text() == "[Graphics]\nFullscreen=0\n"
            assert save.read_bytes() == b"existing synthetic save"
            # Under RecompLauncher, RECOMPLAUNCHER_DATA redirects ROM, saves and config away from LocalAppData.
            isolated_local = root / "isolated-local"
            isolated_local.mkdir()
            recomp_data = updated / "recompdata"
            recomp_env = {**os.environ, "LOCALAPPDATA": str(isolated_local),
                          "RECOMPLAUNCHER_DATA": str(recomp_data)}
            subprocess.run([updated / exe, "--import-rom", rom], cwd=updated, env=recomp_env, check=True)
            recomp_rom, = recomp_data.glob("*.sfc")
            assert recomp_rom.read_bytes() == rom.read_bytes()
            assert (recomp_data / "saves").is_dir()
            assert not (isolated_local / "TMNTIVRecomp").exists()
            empty_rl_env = {**os.environ, "LOCALAPPDATA": str(isolated_local), "RECOMPLAUNCHER_DATA": ""}
            subprocess.run([updated / exe, "--import-rom", rom], cwd=updated, env=empty_rl_env, check=True)
            assert (isolated_local / "TMNTIVRecomp" / recomp_rom.name).read_bytes() == rom.read_bytes()
print("ZIP checksum, manifest, root layout and extraction checks passed.")
