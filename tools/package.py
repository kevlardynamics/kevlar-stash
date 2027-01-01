"""Makes dist/kevlar-stash-vVERSION.zip out of dist/KEVLAR.asi, the pictures and the licences.
    python3 tools/package.py 0.1.0
"""
import hashlib, pathlib, sys, zipfile
here = pathlib.Path(__file__).resolve().parent.parent
version = sys.argv[1] if len(sys.argv) > 1 else sys.exit(__doc__)
pictures = sorted((here / "images").iterdir())
out = here / f"dist/kevlar-stash-v{version}.zip"
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    z.write(here / "dist/KEVLAR.asi", "KEVLAR.asi")
    for p in pictures:
        z.write(p, f"KEVLAR/images/{p.name}")
    for name in ("README.md", "LICENSE", "THIRD_PARTY.md", "CHANGELOG.md"): z.write(here / name, f"KEVLAR/{name}")
    for p in sorted(here.glob("third_party/*/LICENSE")) + [here / "third_party/vicehook/NOTICE.md"]: z.write(p, f"KEVLAR/licences/{p.parent.name}-{p.name}")
print(out.name, hashlib.sha256(out.read_bytes()).hexdigest())
