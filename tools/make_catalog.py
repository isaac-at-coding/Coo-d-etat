#!/usr/bin/env python3
"""Write catalog/index.json, the download list Basecamp reads via logos-repo.json.

Run after publishing a GitHub release, with the same .lgx files in dist/:

    python3 tools/make_catalog.py v0.6.0-beta 2026-12-14T15:56:42Z

Older versions already in the list are kept.
"""
import hashlib, json, sys, tarfile
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = "https://github.com/isaac-at-coding/Coo-d-etat"
PACKAGES = ["coo_d_etat_core", "coo_d_etat"]


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def entry(name, tag, released):
    data = (ROOT / "dist" / f"{name}.lgx").read_bytes()
    with tarfile.open(ROOT / "dist" / f"{name}.lgx") as tar:
        files = {m.name.removeprefix("./"): m for m in tar.getmembers() if m.isfile()}
        manifest = json.load(tar.extractfile(files["manifest.json"]))
        icon = tar.extractfile(files[manifest["icon"]]).read()
    if manifest["name"] != name:
        sys.exit(f"{name}.lgx contains {manifest['name']}")
    icon_name = sha256(icon) + ".png"
    (ROOT / "catalog" / icon_name).write_bytes(icon)
    url = f"{REPO}/releases/download/{tag}/{name}.lgx"
    return {
        "releasedAt": released,
        "publisherRef": tag,
        "url": url,
        "size": len(data),
        "sha256": sha256(data),
        "rootHash": manifest["hashes"]["root"],
        "manifest": manifest,
        "icon": {"path": icon_name, "sha256": sha256(icon), "size": len(icon)},
        "urls": [url],
    }


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    tag, released = sys.argv[1:]
    out = ROOT / "catalog" / "index.json"
    out.parent.mkdir(exist_ok=True)
    old = json.loads(out.read_text()) if out.exists() else {"packages": []}
    history = {p["name"]: p["versions"] for p in old["packages"]}
    packages = []
    for name in PACKAGES:
        new = entry(name, tag, released)
        kept = [v for v in history.get(name, [])
                if v["manifest"]["version"] != new["manifest"]["version"]]
        packages.append({"name": name, "versions": [new] + kept})
    out.write_text(json.dumps({
        "schemaVersion": 2,
        "repositoryName": "coo-d-etat",
        "generatedAt": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "packages": packages,
    }, indent=2, ensure_ascii=False) + "\n")
    print(f"wrote {out}")


main()
