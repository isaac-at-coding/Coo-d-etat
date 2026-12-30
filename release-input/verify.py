import json, sys, tarfile
from pathlib import Path
expected = set()
name = sys.argv[1]
for file in sys.argv[2:]:
    with tarfile.open(file) as tar:
        m = json.load(tar.extractfile(next(f for f in tar if f.name.removeprefix("./") == "manifest.json")))
        assert m["name"] == name and m["version"] == "0.8.5"
        variants = {k.split("/")[1] for k in m["hashes"] if k.startswith("variants/")}
        if Path(file).parent.name == "dist":
            assert variants == expected and len(variants) == 4, variants
            if name.endswith("_core"):
                assert set(m["main"]) == expected
            print(name, sorted(variants))
        else:
            assert len(variants) == 1 and not expected.intersection(variants)
            expected.update(variants)
