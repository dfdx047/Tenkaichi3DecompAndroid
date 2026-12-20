"""Run the project's native demo with two builds and verify the rollback path.

python3 port/tests/performance/duel.py /path/to/gamedata /path/to/R4 /path/to/RC21
Each executable needs its matching .mem and .dat in its own installation.
Only run this against disposable test installations. No player accounts needed.
"""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

def exercise(exe, root, work, depth=0):
    env = {k: v for k, v in os.environ.items() if not k.startswith(('BT3_', 'BT4_'))}
    with tempfile.TemporaryDirectory(dir=work) as temp:
        state = Path(temp) / 'state'
        env.update(BT3_DATA=str(root), BT3_GS='none', BT3_DEMO='1', BT3_SETTINGS='',
                   BT3_SAVES=temp, BT3_NOSOUND='1', BT4_MUSIC_NO_CACHE='1',
                   BT3_UNCAPPED='1', BT4_RENDER_TEST='1', BT4_TEXTURE_UPDATE_SKIP='1')
        if depth:
            env.update(BT3_SYNCTEST='354', BT3_SYNCTEST_DEPTH=str(depth),
                       BT3_SYNCTEST_ROLL='1', BT3_GS_VERBOSE='1')
        else:
            env['BT3_HASH'] = str(state)
        run = subprocess.run([str(exe)], cwd=exe.parent, env=env, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, timeout=240)
        text = run.stdout.decode(errors='replace')
        if run.returncode or 'battle finished' not in text:
            raise RuntimeError(text[-1600:])
        if depth:
            reports = re.findall(r'sync: (\d+) blanks each run twice, rewinding (\d+) at a time; (\d+) ended differently', text)
            if not reports or int(reports[-1][0]) < 2400 or int(reports[-1][1]) != depth:
                raise RuntimeError('Incomplete rollback test: ' + text[-1000:])
            if 'sync: blank ' in text or any(int(bad) for _, _, bad in reports):
                raise RuntimeError('Divergence at depth %d: %s' % (depth, text[-1800:]))
            print(exe.name, 'depth', depth, 'PASS', reports[-1][0], 'intervals checked at last report')
            return
        # The whole process hash can differ across links (addresses differ).
        # Retain time, battle hash, HP, position, clock and random state.
        records = []
        for line in state.read_bytes().splitlines():
            blank, _, detail = line.split(b' ', 2)
            records.append(blank + b' ' + detail)
        if sum(b' hp ' in line for line in records) < 2400:
            raise RuntimeError('Incomplete battle log')
        print(exe.name, len(records), hashlib.sha256(b'\n'.join(records)).hexdigest(), flush=True)
        return records

def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    root, original, patched = (Path(x).resolve(strict=True) for x in sys.argv[1:])
    with tempfile.TemporaryDirectory() as work:
        a = exercise(original, root, work)
        b = exercise(patched, root, work)
        if a != b:
            raise RuntimeError('Battle traces differ')
        for depth in (1, 4, 8, 12):
            exercise(patched, root, work, depth)

if __name__ == '__main__':
    main()
