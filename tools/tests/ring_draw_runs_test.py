"""The render ring's draw runs (backend/render_thread.cpp, renut_ring_draw_runs) with four drawing threads that take turns: every
draw runs once, each thread's in its order, and pushes that are ordered between the threads stay so, while the drawing thread
(renut_ring_run_owner_turns, port 782) changes hundreds of times. The program's own text is compiled with stand-ins for the
rest. Needs a host C++ compiler (CXX, or clang++/g++); skipped without.
"""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, '..', '..', 'app', 'src', 'renut_engine', 'gpu', 'backend', 'render_thread.cpp')


def part(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i)]


def main():
    cxx = os.environ.get('CXX') or shutil.which('clang++') or shutil.which('g++') or \
        next((p for p in (r'C:\devkitPro\msys2\clang64\bin\clang++.exe', r'C:\Program Files\LLVM\bin\clang++.exe') if os.path.exists(p)), None)
    if not cxx:
        print('SKIP: no host C++ compiler')
        return 0
    text = open(SOURCE, encoding='utf-8').read().replace('\r\n', '\n')
    stand = open(os.path.join(HERE, 'ring_draw_runs_test.cpp.in'), encoding='utf-8').read()
    state = part(text, 'constexpr uint64_t kRunClosed', 'bool CloseRingRun(uint64_t pos, int who, bool wake);  // below')
    owner = part(text, 'inline uintptr_t ThreadKey()', "// A run's draws, run as one item")
    runs = part(text, 'void RunRingNothing(', 'template <typename Fill>\n[[gnu::hot]] bool PushRingWith')
    bad = 0
    with tempfile.TemporaryDirectory() as d:
        src, exe = os.path.join(d, 't.cpp'), os.path.join(d, 't.exe')
        open(src, 'w', encoding='utf-8').write(stand.replace('@STATE@', state).replace('@OWNER@', owner).replace('@RUNS@', runs))
        extra = ['-static'] if os.name == 'nt' else ['-pthread']
        r = subprocess.run([cxx, '-std=c++20', '-O2', '-Wno-deprecated', '-o', exe, src, *extra], capture_output=True, text=True)
        if r.returncode:
            print(r.stderr[:3000])
            return 1
        for turns in ('16', '1', '2', '64', '0', '16', '1'):
            p = subprocess.run([exe, turns], capture_output=True, text=True, timeout=120)
            print('turns %-3s %s' % (turns, p.stdout.strip() or 'exit %d' % p.returncode))
            bad += p.returncode != 0
    print('FAIL' if bad else 'PASS')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
