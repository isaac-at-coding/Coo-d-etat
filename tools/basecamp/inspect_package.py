"""Check native plugin format and architecture, UI assets and package versions."""
import json
from pathlib import Path
import sys
import tarfile

system, part, package = sys.argv[1:]
meta = json.loads(Path(part, "metadata.json").read_text())
with tarfile.open(package) as archive:
    files = {f.name.removeprefix("./"): f for f in archive.getmembers() if f.isfile()}
    manifest = json.load(archive.extractfile(files["manifest.json"]))
    for key in ("name", "type", "version"):
        if manifest[key] != meta[key]:
            raise ValueError(f"{key} mismatch in {package}")
    if part == "core":
        suffix = {"x86_64-windows": ".dll", "x86_64-darwin": ".dylib",
                  "aarch64-darwin": ".dylib"}.get(system, ".so")
        plugin, = [f for path, f in files.items() if path.endswith(meta["main"] + suffix)]
        header = archive.extractfile(plugin).read(4096)
        if suffix == ".dll":
            offset = int.from_bytes(header[60:64], "little")
            ok = header[:2] == b"MZ" and header[offset:offset+6] == b"PE\0\0\x64\x86"
        elif suffix == ".so":
            machine = {"x86_64-linux": 62, "aarch64-linux": 183}[system]
            ok = header[:6] == b"\x7fELF\x02\x01" and int.from_bytes(header[18:20], "little") == machine
        else:
            ok = header[:4] == b"\xcf\xfa\xed\xfe" and header[4] == (12 if system.startswith("aarch64") else 7)
        if not ok:
            raise ValueError(f"Invalid plugin architecture for {system}")
    else:
        for name in ("qml/Main.qml", "qml/assets/sfx/kamikaze.wav", "qml/assets/fowlitzer/explosion_24.png"):
            if not any(path.endswith("/" + name) for path in files):
                raise ValueError(f"Missing {name}")
print(system, meta["name"], meta["version"], "OK")
