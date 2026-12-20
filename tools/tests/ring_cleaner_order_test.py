"""The upload ring cleaner (backend/video.cpp, RingCleaner) with work and ranges and two waiting threads: a range is
cleaned only after the work queued before it, and nobody goes on before what they wait for is done.

The class's own text is compiled with stand-ins for the rest. 'old' takes out the jobs waiting threads run (taken_), to see
that the test finds what the audit of 2026-12-15 found. Needs a host C++ compiler (CXX, or clang++/g++); skipped without.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
VIDEO = os.path.join(HERE, '..', '..', 'app', 'src', 'renut_engine', 'gpu', 'backend', 'video.cpp')


def class_text(text):
    text = text.replace('\r\n', '\n')
    start = text.index('class RingCleaner {')
    return text[start:text.index('\n};\n', start) + 4]


def main():
    cxx = os.environ.get('CXX') or shutil.which('clang++') or shutil.which('g++') or \
        next((p for p in (r'C:\devkitPro\msys2\clang64\bin\clang++.exe', r'C:\Program Files\LLVM\bin\clang++.exe') if os.path.exists(p)), None)
    if not cxx:
        print('SKIP: no host C++ compiler')
        return 0
    body = class_text(open(VIDEO, encoding='utf-8').read())
    stand = open(os.path.join(HERE, 'ring_cleaner_order_test.cpp.in'), encoding='utf-8').read()
    old, n = re.subn(r'return std::any_of\(taken_.*\n', 'return false && ticket;\n', body)
    assert n == 1, 'TakenLocked not found'
    assert 'work_done_ < work_issued_ ? last_work_ticket_ : 0' in body
    bad = 0
    with tempfile.TemporaryDirectory() as d:
        for name, text in (('new', body), ('old', old)):
            src, exe = os.path.join(d, name + '.cpp'), os.path.join(d, name + '.exe')
            open(src, 'w', encoding='utf-8').write(stand.replace('@CLASS@', text))
            extra = ['-static'] if os.name == 'nt' else ['-pthread']
            r = subprocess.run([cxx, '-std=c++20', '-O2', '-o', exe, src, *extra], capture_output=True, text=True)
            if r.returncode:
                print(r.stderr[:2000])
                return 1
            fails = 0
            for i in range(4):
                p = subprocess.run([exe] + (['no-take-over'] if i & 1 else []), capture_output=True, text=True, timeout=120)
                print(name, p.stdout.strip())
                fails += p.returncode != 0
            if name == 'new':
                bad += fails
            elif not fails:
                print('(the old form was not caught this time)')
    print('FAIL' if bad else 'PASS')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
