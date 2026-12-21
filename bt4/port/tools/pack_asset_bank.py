"""Pack the BT4 archives and original BT3 models into one indexed asset bank."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from itertools import islice
from pathlib import Path
import os
import tempfile
import re
import struct
import zlib
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo

GROUPS = ("pzs4us0", "pzs4us1", "pzs4us2", "pzs4us3", "pzs3us1")
HEADER = struct.Struct("<8sII")
ENTRY = struct.Struct("<IIQII")
MAX_FILE_SIZE = 64 * 1024 * 1024
SOURCE_ROOT = Path(__file__).resolve().parents[2]


def bt3_appearance_keys():
    """Return the indices looked up by warrior_src for original BT3 appearances."""
    src = (SOURCE_ROOT / "port/src/plat_mods.c").read_text(encoding="utf-8")
    prefixes = (SOURCE_ROOT / "port/src/plat_mods_prefix.inc").read_text(encoding="utf-8")
    roster_size = len(re.findall(r'"[^"\n]*"', prefixes))
    if not roster_size:
        raise ValueError("Empty BT3 appearance roster")
    keys = set()
    for constant, entries_per_fighter in (("MODEL_FILE", 10), ("FACE_FILE", 1), ("DATA_FILE", 2)):
        base = int(re.search(rf"^#define {constant} (\w+)$", src, re.M)[1], 0) - 1
        keys.update(range(base, base + entries_per_fighter * roster_size))
    return keys


def bt3_appearance_files(bt3_data):
    folder = bt3_data / GROUPS[-1]
    for index in sorted(bt3_appearance_keys()):
        path = folder / f"{index:05d}.bin"
        if not path.is_file():
            raise ValueError(f"Missing BT3 appearance entry: {path}")
        yield ((len(GROUPS) - 1) << 24 | index, path)


def write_bank(out, bt4_data, bt3_data, progress=None):
    files = []
    for group, name in enumerate(GROUPS[:-1]):
        folder = bt4_data / name
        items = []
        for path in folder.iterdir():
            if not path.is_file() or not re.fullmatch(r"[0-9]{1,6}[.]bin", path.name):
                raise ValueError(f"Invalid archive entry: {path}")
            items.append((group << 24 | int(path.stem), path))
        if not items:
            raise ValueError(f"Empty archive folder: {folder}")
        files.extend(sorted(items))
    files.extend(bt3_appearance_files(bt3_data))
    return write_entries(out, files, progress)


def read_entry(path):
    with path.open("rb") as source:
        data = source.read(MAX_FILE_SIZE + 1)
    if len(data) > MAX_FILE_SIZE:
        raise ValueError(f"Archive entry exceeds the runtime limit: {path}")
    compressed = zlib.compress(data, 7)
    stored = compressed if len(compressed) < len(data) else data
    return sha256(data).digest(), len(data), zlib.crc32(data), stored


def write_entries(out, files, progress=None):
    if not files:
        raise ValueError("No archive entries")
    if len({key for key, _ in files}) != len(files):
        raise ValueError("Duplicate archive entry number")

    out.write(HEADER.pack(b"BT4BANK1", len(files), 0))
    offset = HEADER.size
    unique = {}
    index = bytearray()
    previous_group = files[0][0] >> 24
    workers = min(6, os.cpu_count() or 1)
    pending = iter(files)
    with ThreadPoolExecutor(max_workers=workers) as pool:
        while batch := list(islice(pending, workers * 2)):
            encoded = pool.map(read_entry, (path for _, path in batch))
            for (key, _), (digest, size, crc, stored) in zip(batch, encoded):
                group = key >> 24
                if progress and group != previous_group:
                    progress(GROUPS[previous_group], offset)
                previous_group = group
                record = unique.get(digest)
                if record is None:
                    record = size, offset, len(stored), crc
                    unique[digest] = record
                    out.write(stored)
                    offset += len(stored)
                index.extend(ENTRY.pack(key, *record))
    out.write(index)
    if progress:
        progress(GROUPS[previous_group], offset)
    return len(files), len(unique), offset + len(index)



def write_portable(archive, runtime, bt4_data, bt3_data, progress=None):
    for name in ("BT4decomp.exe", "BT4decomp.dat", "SDL3.dll"):
        if not (runtime / name).is_file():
            raise ValueError(f"Missing packaged Windows runtime file: {name}")
    for path in sorted(runtime.rglob("*")):
        relative = path.relative_to(runtime)
        if relative.parts[0] in ("gamedata", "bt3-assets", "saves") or relative.name == "settings.ini":
            continue
        if path.is_file():
            archive.write(path, relative.as_posix())
    for name in (".bt4-language", ".installed-bt4-b14rev2"):
        archive.write(bt4_data / name, f"gamedata/{name}")
    for folder in ("disc", "game-text"):
        for path in sorted((bt4_data / folder).rglob("*")):
            if path.is_file():
                archive.write(path, "gamedata/" + path.relative_to(bt4_data).as_posix())
    member = ZipInfo("gamedata/assets.b4p")
    member.compress_type = ZIP_STORED
    with archive.open(member, "w", force_zip64=True) as out:
        return write_bank(out, bt4_data, bt3_data, progress)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bt4_data", type=Path)
    parser.add_argument("bt3_data", type=Path)
    parser.add_argument("target", type=Path)
    parser.add_argument("--runtime", type=Path, help="create a portable ZIP from this packaged Windows runtime")
    args = parser.parse_args()
    if args.target.exists():
        parser.error(f"target already exists: {args.target}")
    with tempfile.NamedTemporaryFile(dir=args.target.parent, prefix=args.target.name + ".", suffix=".partial", delete=False) as stream:
        partial = Path(stream.name)
    try:
        if args.runtime:
            with ZipFile(partial, "w", ZIP_DEFLATED, compresslevel=6) as archive:
                result = write_portable(archive, args.runtime, args.bt4_data, args.bt3_data)
            with ZipFile(partial) as archive:
                damaged = archive.testzip()
                if damaged:
                    raise ValueError(f"ZIP verification failed: {damaged}")
        else:
            with partial.open("wb") as out:
                result = write_bank(out, args.bt4_data, args.bt3_data)
        os.link(partial, args.target)
    finally:
        partial.unlink()
    print(f"{result[0]} entries, {result[1]} distinct inputs, {result[2]} bytes")


if __name__ == "__main__":
    main()
