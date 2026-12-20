"""Build optional cumulative hotfixes alongside the unchanged full ZIPs."""
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path
from zipfile import ZipFile
import update_key

PLATFORMS = ('windows-x64', 'linux-x64', 'macos-arm64')


def version(tag):
    m = re.fullmatch(r'v(\d{1,9})\.(\d{1,9})\.(\d{1,9})\.(\d{1,9})-R(\d{1,9})(?:\.(\d{1,9}))?', tag)
    if not m:
        raise ValueError('Expected a canonical BT4 release tag')
    return tuple(map(int, m.groups('0')))


def gh(path):
    return subprocess.check_output(['gh', 'api', '-H', 'Accept: application/octet-stream', path])


def latest_base(repo, target):
    latest = json.loads(subprocess.check_output(['gh', 'api', repo + '/releases/latest']))
    tag = latest['tag_name']
    if version(tag) >= version(target):
        raise ValueError('Hotfix must advance Latest')
    name = 'BT4decomp-windows-x64.zip'
    assets = {a['name']: a['id'] for a in latest['assets']}
    if not any(k.endswith(('.plan', '.plan.sig')) for k in assets):
        return tag
    def read(suffix):
        return gh(repo + '/releases/assets/' + str(assets[name + suffix]))
    data = read('.plan')
    if not update_key.verify(update_key.header_key(), data, bytes.fromhex(read('.plan.sig').decode())):
        raise ValueError('Untrusted previous plan')
    magic, base, previous, platform, digest = data.decode().splitlines()[0].split()
    if (magic, previous, platform) != ('BT4-HF1', tag, name) or version(base) >= version(tag):
        raise ValueError('Wrong previous plan')
    return base


def sha(stream):
    h = hashlib.sha256()
    for block in iter(lambda: stream.read(1048576), b''):
        h.update(block)
    return h.hexdigest()


def build(full, base, target):
    if version(base) >= version(target):
        raise ValueError('Wrong base')
    small = full.with_name(full.name + '.hotfix.zip')
    plan = full.with_name(full.name + '.plan')
    required = []
    seen = set()
    exe = 'BT4decomp.exe' if 'windows' in full.name else 'BT4decomp'
    with ZipFile(full) as src, ZipFile(small, 'w') as out:
        for item in src.infolist():
            if item.is_dir():
                continue
            path = item.filename
            rel = path.removeprefix('BT4decomp/')
            if (rel == path or rel.lower() in seen or any(c in rel for c in '\r\n\\:\x00')
                    or any(p in ('', '.', '..') for p in rel.split('/')) or len(rel.encode()) > 510):
                raise ValueError(path)
            seen.add(rel.lower())
            if rel.startswith(('modern_renders/', 'tbo/')):
                with src.open(item) as f:
                    required.append(sha(f) + ' ' + rel)
            else:
                out.writestr(item, src.read(item))
    if not {exe.lower(), exe.lower()+'.mem', 'bt4decomp.dat', 'bt4_version.txt'} <= seen:
        raise ValueError('Missing runtime')
    if not all(any(row[65:].startswith(prefix) for row in required) for prefix in ('modern_renders/', 'tbo/')):
        raise ValueError('Missing full resources')
    with small.open('rb') as f:
        header = f'BT4-HF1 {base} {target} {full.name} {sha(f)}'
    data = ('\n'.join([header, *sorted(required)]) + '\n').encode()
    if len(data) > 1048576 or small.stat().st_size >= full.stat().st_size:
        raise ValueError('Invalid hotfix size')
    plan.write_bytes(data)
    print(header, len(required), 'verified base files required')


if __name__ == '__main__':
    target = os.environ['GITHUB_REF_NAME']
    base = latest_base('repos/' + os.environ['GITHUB_REPOSITORY'], target)
    for platform in PLATFORMS:
        build(Path('release-assets') / f'BT4decomp-{platform}.zip', base, target)
