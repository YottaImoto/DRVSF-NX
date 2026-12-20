#!/usr/bin/env python3
"""pgr3-nx (2026-12-01): two builds of uam on the same shaders, their DKSH compared byte for byte (a compiler fix that
must not change what the compiler gives where it already worked). Each GLSL file (and any extra variant texts) is
compiled by both with a time limit; the report says per file: same, different, or how each failed.

  python tools/uam_ab_compare.py OLD_UAM NEW_UAM GLSL_DIR [--extra FILE.glsl ...] [--jobs 8] [--timeout 600]
"""
import argparse
import concurrent.futures
import os
import subprocess
import sys
import tempfile


def compile_one(uam, src, stage, timeout):
    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.join(tmp, 'v.dksh')
        try:
            r = subprocess.run([uam, '-s', stage, '-o', out, src], capture_output=True, text=True, timeout=timeout)
        except subprocess.TimeoutExpired:
            return None, 'timeout'
        if r.returncode != 0 or not os.path.isfile(out):
            return None, f'failed (exit {r.returncode})'
        return open(out, 'rb').read(), ''


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('old')
    ap.add_argument('new')
    ap.add_argument('glsl')
    ap.add_argument('--extra', action='append', default=[])
    ap.add_argument('--jobs', type=int, default=8)
    ap.add_argument('--timeout', type=int, default=600)
    a = ap.parse_args()
    files = sorted(os.path.join(a.glsl, f) for f in os.listdir(a.glsl) if f.endswith('.glsl')) + a.extra

    def job(src):
        name = os.path.basename(src)
        stage = 'vert' if name.startswith('vs_') else 'frag'
        old, why_old = compile_one(a.old, src, stage, a.timeout)
        new, why_new = compile_one(a.new, src, stage, a.timeout)
        if old is not None and new is not None:
            return name, 'same' if old == new else 'DIFFERENT'
        return name, f'old {why_old or "ok"}, new {why_new or "ok"}'

    counts = {}
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for name, what in ex.map(job, files):
            counts[what] = counts.get(what, 0) + 1
            if what != 'same':
                print(f'{name}: {what}', flush=True)
    print(f'uam_ab_compare: {len(files)} files: ' + ', '.join(f'{v} {k}' for k, v in sorted(counts.items())))


if __name__ == '__main__':
    main()
