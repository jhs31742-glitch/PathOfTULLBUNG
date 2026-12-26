"""Verify original archives, optionally rebuild both with a local DLL."""
from pathlib import Path
import argparse, hashlib, json, zipfile

def digest(data):
    return hashlib.sha256(data).hexdigest()

def validate(archive, entries):
    with zipfile.ZipFile(archive) as z:
        if len(z.namelist()) != len(entries) or set(z.namelist()) != set(entries):
            raise ValueError(f"Unexpected contents in {archive}")
        for key, expected in entries.items():
            if digest(z.read(key)) != expected:
                raise ValueError(f"Bad digest for {key}")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archives", type=Path)
    p.add_argument("--dll", type=Path)
    p.add_argument("--out", type=Path)
    a = p.parse_args()
    if bool(a.dll) != bool(a.out):
        p.error("Use --dll and --out together")
    manifest = json.loads(Path(__file__).with_name("manifest.json").read_text(encoding="utf-8-sig"))
    for name, spec in manifest.items():
        src = a.archives / name
        if digest(src.read_bytes()) != spec["sha256"]:
            raise ValueError(f"Archive digest mismatch for {src}")
        validate(src, spec["entries"])
        print("Verified", name, len(spec["entries"]))
    if not a.dll:
        return
    dll = a.dll.read_bytes()
    a.out.mkdir(parents=True, exist_ok=False)
    for name, spec in manifest.items():
        contents = spec["entries"].copy()
        key, = [k for k in contents if k.lower().endswith(".dll")]
        if Path(key).name.lower() != a.dll.name.lower():
            raise ValueError("Wrong DLL filename")
        dst = a.out / ("rebuilt-" + name)
        with zipfile.ZipFile(a.archives / name) as z, zipfile.ZipFile(dst, "x", zipfile.ZIP_DEFLATED) as out:
            for item in contents:
                out.writestr(item, dll if item == key else z.read(item))
        contents[key] = digest(dll)
        validate(dst, contents)
        print("Rebuilt and checked", dst, digest(dst.read_bytes()))

if __name__ == "__main__":
    main()
