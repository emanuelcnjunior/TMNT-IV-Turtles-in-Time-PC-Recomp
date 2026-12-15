"""Check RecompLauncher metadata on public CI and the profile on the release runner."""
import argparse
import json
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[1]
profile = json.loads((root / "recomplauncher.json").read_text("utf-8"))
parser = argparse.ArgumentParser()
parser.add_argument("--runtime", action="store_true", help="check the initialized runtime offline")
args = parser.parse_args()
if args.runtime:
    sources = root / "snesrecomp/runner/src"
    versions = set()
    for path in sources.rglob("*.c"):
        text = path.read_text("utf-8", errors="replace")
        versions.update(re.findall(r"graphics_?profile_?version\s*=\s*(\d+)\b", text, re.I))
    if versions != {profile["config"][0]["new"]["Graphics/GraphicsProfileVersion"]}:
        raise SystemExit("Check the runtime checkout and RecompLauncher GraphicsProfileVersion.")
else:
    from jsonschema import Draft7Validator
    url = "https://recomplauncher.com/schema/recomplauncher.json"
    assert profile["$schema"] == url
    schema = json.loads(subprocess.check_output(
        ["curl", "--fail", "--silent", "--show-error", "--max-time", "30", url]))
    Draft7Validator.check_schema(schema)
    Draft7Validator(schema).validate(profile)
    identity = dict(line.split("=", 1) for line in
                    (root / "rom_identity.txt").read_text("utf-8").splitlines()
                    if "=" in line and not line.lstrip().startswith("#"))
    identity = {k.strip(): v.strip() for k, v in identity.items()}
    game, = profile["inputs"]
    dump, = game["dumps"]
    assert game["id"] == "game" and dump["size"] == 1048576
    assert dump["crc32"].lower() == identity["expected_crc32"].lower()
    step = profile["prepare"]
    assert step["done"] == ["{data}/" + identity["rom_file"]]
    assert step["program"] == profile["start"]["program"] == ["TmntIvTurtlesInTimeSNESRecomp.exe"]
    assert step["args"] == ["--prepare", "--game={input:game}"] and step["keeps_copy"]
    assert set(profile["saves"]) == {"{data}/saves", "{data}/config.ini", "{data}/keybinds.ini"}
print("RecompLauncher checks passed.")
