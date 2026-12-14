"""Validate board metadata against the published schema and the build identity."""
import json
from pathlib import Path
import subprocess

from jsonschema import Draft202012Validator

root = Path(__file__).resolve().parents[1]
metadata = json.loads((root / ".recomp.json").read_text(encoding="utf-8"))
schema_url = "https://recomp.fyi/schema/v1.json"
assert metadata["$schema"] == schema_url
schema = json.loads(subprocess.check_output(["curl", "--fail", "--silent", "--show-error",
                                             "--max-time", "30", schema_url]))
Draft202012Validator.check_schema(schema)
Draft202012Validator(schema).validate(metadata)
identity = dict(line.strip().split("=", 1) for line in
                (root / "rom_identity.txt").read_text(encoding="utf-8").splitlines()
                if line.strip() and not line.startswith("#"))
identity = {key.strip(): value.strip() for key, value in identity.items()}
assert metadata["original"]["sha1"] == identity["expected_sha1"]
assert metadata["original"]["region"] == identity["region"]
print("Official schema and ROM identity verified.")
