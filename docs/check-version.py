"""Check the version embedded in the native app, deploy scripts and prototype."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
version = (root / "VERSION").read_text().strip()
if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
    raise SystemExit("Expected X.Y.Z in VERSION")
code = version.replace(".", "")
app = "Orbit" + code
for name, expected in {
    "src/settings.inc": ["·   " + version + '"'],
    "src/build.sh": ["build/" + app + "/orbit"],
    "src/package.sh": ["Orbit-beta" + version + ".zip", app + "/orbit"],
    "src/tests/icon.sh": [app + "/icon.png"],
    "src/launch.sh": [app + "-check/"],
    "src/test.sh": [app + "-check", "orbit" + code + "-test.log"],
    "src/regression.inc": ["orbit" + code + "-%s.raw"],
    "prototype/prototype.html": ["Beta " + version + " ·", "BETA " + version + "　", "·　" + version + "</button>"],
}.items():
    text = (root / name).read_text()
    for token in expected:
        if token not in text:
            raise SystemExit(f"{name} missing {token}")
print("Version OK", version)
