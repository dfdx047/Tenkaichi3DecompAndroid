"""Add the original BT3 appearance bank to signed-updater inputs."""
import argparse
from copy import copy
import hashlib
from pathlib import Path
import shutil
import struct
import tempfile
from zipfile import ZipFile, ZipInfo, ZIP_STORED

BANK_PATH = 'BT4decomp/bt3-models/assets.b4p'
EXPECTED_SHA256 = '8fab2442498f9662e37a2011ee65fe222d0a939f7c14f232c495a3c72839190a'
PLATFORMS = ('windows-x64', 'linux-x64', 'macos-arm64')


def file_hash(file):
    digest = hashlib.sha256()
    for chunk in iter(lambda: file.read(1024 * 1024), b''):
        digest.update(chunk)
    return digest.hexdigest()


def bundle(archive, bank):
    with tempfile.NamedTemporaryFile(dir=archive.parent, suffix='.zip', delete=False) as file:
        output = Path(file.name)
    try:
        with ZipFile(archive) as source, ZipFile(output, 'w') as result:
            assert BANK_PATH not in source.namelist()
            for member in source.infolist():
                assert member.filename.startswith('BT4decomp/')
                with source.open(member) as contents, result.open(copy(member), 'w') as dest:
                    shutil.copyfileobj(contents, dest, 1024 * 1024)
            member = ZipInfo(BANK_PATH, (2026, 12, 1, 0, 0, 0))
            member.compress_type = ZIP_STORED
            member.create_system = 3
            member.external_attr = 0o100644 << 16
            with bank.open('rb') as contents, result.open(member, 'w') as dest:
                shutil.copyfileobj(contents, dest, 1024 * 1024)
        with ZipFile(archive) as source, ZipFile(output) as result:
            before = [(m.filename, m.CRC, m.file_size, m.external_attr) for m in source.infolist()]
            after = [(m.filename, m.CRC, m.file_size, m.external_attr) for m in result.infolist()]
            assert after[:-1] == before and after[-1][0] == BANK_PATH
            with result.open(BANK_PATH) as contents:
                assert file_hash(contents) == EXPECTED_SHA256
        output.replace(archive)
    finally:
        output.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('assets', type=Path)
    parser.add_argument('bank', type=Path)
    args = parser.parse_args()
    with args.bank.open('rb') as file:
        magic, count, _ = struct.unpack('<8sII', file.read(16))
        file.seek(0)
        if magic != b'BT4BANK1' or count != 2093 or file_hash(file) != EXPECTED_SHA256:
            raise SystemExit('Unexpected BT3 appearance bank')
    for platform in PLATFORMS:
        bundle(args.assets / f'BT4decomp-{platform}.zip', args.bank)


if __name__ == '__main__':
    main()

