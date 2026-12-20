#!/usr/bin/env python3
"""tools/miss_replay.cpp and tools/prefetch_tune.py (game-code idea 206): a made-up trace, a list whose nodes lie 1,840 bytes
apart and an array of pointers to nodes that lie anywhere and point on to other cold places. The replay has to put the right
price on each kind of rule; the tuner has to find them by itself, the numbers too, and none where nothing can be won.
  python tools/tests/prefetch_tune_test.py      (devkitPro's clang++)"""
import os
import random
import struct
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import prefetch_ahead as pa  # noqa: E402

CLANG = 'C:/devkitPro/msys2/clang64/bin/clang++.exe'
CODE = r'''DEFINE_REX_FUNC(sub_82000000) {
	// lwz r31,1500(r31)
	r31.u64 = REX_LOAD_D_U32(r31.u32, 1500);
	// lfs f0,1460(r31)
	f0.f64 = double(REX_LOAD_D_F32(r31.u32, 1460));
	// lwz r9,0(r7)
	r9.u64 = REX_LOAD_D_U32(r7.u32, 0);
	// lwz r4,0(r8)
	r4.u64 = REX_LOAD_D_U32(r8.u32, 0);
	// lwz r5,20(r4)
	r5.u64 = REX_LOAD_D_U32(r4.u32, 20);
	// lwz r6,36(r4)
	r6.u64 = REX_LOAD_D_U32(r4.u32, 36);
	// lwz r7,8(r6)
	r7.u64 = REX_LOAD_D_U32(r6.u32, 8);
	// lwz r3,0(r10)
	r3.u64 = REX_LOAD_D_U32(r10.u32, 0);
	// lwz r3,4(r3)
	r3.u64 = REX_LOAD_D_U32(r3.u32, 4);
	// lwz r12,0(r11)
	r12.u64 = REX_LOAD_D_U32(r11.u32, 0);
	// lwz r13,12(r12)
	r13.u64 = REX_LOAD_D_U32(r12.u32, 12);
	// lwz r14,20(r13)
	r14.u64 = REX_LOAD_D_U32(r13.u32, 20);
	// lwz r15,8(r14)
	r15.u64 = REX_LOAD_D_U32(r14.u32, 8);
	// lwz r16,0(r17)
	r16.u64 = REX_LOAD_D_U32(r17.u32, 0);
	// lwz r18,4(r16)
	r18.u64 = REX_LOAD_D_U32(r16.u32, 4);
	// lbzx r19,r20,r21
	r19.u64 = REX_LOAD_U8(r20.u32 + r21.u32);
}
'''
NAMES = ''.join('%d C:/x/app/generated/a_recomp.0.cpp %d\n' % (i, 2 * i + 1) for i in range(1, 17))
N = 6000
bad = []


def check(name, ok, seen=''):
    print('%-86s %s' % (name, 'ok' if ok else 'WRONG %s' % (seen,)))
    if not ok:
        bad.append(name)


def trace(path, seed):
    rnd, out = random.Random(seed), []

    def rec(ea, value, site, th=1):
        out.append(struct.pack('<III', ea & 0xFFFFFFFF, value & 0xFFFFFFFF, site | th << 24))

    def work(n, th=1):
        for k in range(n):
            rec(0x7000 + 4 * (k & 15), 0, 3, th)
    p = 0xA1000000
    for _ in range(N):      # the list: the node, a field of it
        q = p + 1840
        rec(p + 1500, q, 1)
        rec(q + 1460, 0, 2)
        work(100)
        p = q
    ptr = [0xB0000000 + 4096 * rnd.randrange(60000) for _ in range(N)]
    sub = [0xC0000000 + 4096 * rnd.randrange(60000) for _ in range(N)]
    for i in range(N):      # the array: the entry's node, its field, its pointer, what that points to
        rec(0xA0800000 + 4 * i, ptr[i], 4)
        rec(ptr[i] + 20, 0, 5)
        rec(ptr[i] + 36, sub[i], 6)
        rec(sub[i] + 8, 0, 7)
        work(100)
    cold = [[0xB0000000 + 4096 * rnd.randrange(60000) for _ in range(N)] for _ in range(3)]
    for i in range(N):      # a third thread: an array's entry, its pointer at 12, that one's at 20, a field there
        rec(0xA0A00000 + 4 * i, cold[0][i], 10, 3)
        rec(cold[0][i] + 12, cold[1][i], 11, 3)
        rec(cold[1][i] + 20, cold[2][i], 12, 3)
        rec(cold[2][i] + 8, 0, 13, 3)
        work(100, 3)
    for i in range(N):      # a pointer from the same place every time, to somewhere new, read at once: nothing to win
        q = 0xB0000000 + 4096 * rnd.randrange(60000)
        rec(0xA0900000, q, 8, 2)
        rec(q + 4, 0, 9, 2)
        work(100, 2)
    wheel = [0xB0000000 + 4096 * rnd.randrange(60000) for _ in range(500)]
    for i in range(N):      # a fourth thread: places without any order, but the same ones round after round (a frame's objects)
        rec(0xA0B00000, wheel[i % 500], 14, 4)
        rec(wheel[i % 500] + 4, 0, 15, 4)
        work(100, 4)
    places = [0xD0000000 + 4096 * rnd.randrange(8000) for _ in range(500)]
    for i in range(N):      # and a fifth: a table's places, no pointer to them anywhere
        rec(places[i % 500], 0, 16, 5)
        work(100, 5)
    open(path, 'wb').write(b''.join(out))


with tempfile.TemporaryDirectory(prefix='a b') as d:
    env = dict(os.environ, PATH=os.path.dirname(CLANG) + ';' + os.environ['PATH'])
    exe = os.path.join(d, 'miss_replay.exe')
    r = subprocess.run([CLANG, '-std=c++23', '-O2', '-static', '-I' + os.path.join(ROOT, 'app', 'src'), '-I' + os.path.join(ROOT, 'sdk', 'include'), os.path.join(ROOT, 'tools', 'miss_replay.cpp'), '-o', exe],
                       capture_output=True, text=True, env=env)
    if r.returncode:
        print(r.stderr[:3000])
        sys.exit('miss_replay does not compile')
    a, b, sets = (os.path.join(d, x) for x in ('a.bin', 'b.bin', 'sets.txt'))
    trace(a, 1)
    trace(b, 2)
    open(sets, 'w').write('set none\nset A\n1 lines 3300\nset Afar\n1 lines 3300f\nset wrong\n1 lines 60000\nset B\n4 array 8 20\nset via\n4 array 8 20 36\n4 via 4 36 8\n'
                          'set list\n1 list 1500 1460\nset log\n14 log 2 10 4\nset logat\n16 logat 2 10 0\n')
    got = {l.split()[0]: int(l.split()[1]) for l in subprocess.run([exe, a, '--memory', '240', '--window', '36', '--fills', '6', '--far', '16', '--sets', sets], capture_output=True, text=True).stdout.splitlines()}
    save = {k: (got['none'] - v) / N for k, v in got.items()}
    check('the next node asked for: its wait (about 150 cycles) gone', 140 <= save['A'] <= 170, save['A'])
    check('into the L2: nearly as good', save['A'] - 20 <= save['Afar'] < save['A'], save['Afar'])
    check('a wrong address: nothing but its own cost', -3 <= save['wrong'] <= 1, save['wrong'])
    check('the list by its link', save['list'] >= 120, save['list'])
    check('the array, and the pointer in its entry: more again', 200 <= save['B'] <= 250 and 350 <= save['via'] <= 400, (save['B'], save['via']))
    check('no order but the last round\'s: written down and told', 110 <= save['log'] <= 150, save['log'])
    check('the same of addresses no pointer led to', 110 <= save['logat'] <= 150, save['logat'])
    for sub in ('gen', 'raw'):
        os.mkdir(os.path.join(d, sub))
        open(os.path.join(d, sub, 'a_recomp.0.cpp'), 'w', newline='\n').write(CODE)
    open(os.path.join(d, 'sites.txt'), 'w').write(NAMES)
    out = os.path.join(d, 'rules.txt')
    r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'prefetch_tune.py'), a, b, '--sites', os.path.join(d, 'sites.txt'), '--gen', os.path.join(d, 'gen'),
                        '--raw', os.path.join(d, 'raw'), '--replay', exe, '--model', '--memory 240 --window 36 --fills 6 --far 16', '--logs', '--out', out], capture_output=True, text=True)
    print('\n'.join('    ' + l for l in r.stdout.splitlines()[-9:]))
    check('the tuner runs', r.returncode == 0, r.stderr[-600:])
    check('its rules so far are gone when it ends', not os.path.exists(out + '.part'))
    part = os.path.join(d, 'some.txt')      # tools/miss_left.py: the list's rule only, so the array's chain is what is left
    open(part, 'w').write('82000000 lines 3300 3340\n')
    l = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'miss_left.py'), a, '--sites', os.path.join(d, 'sites.txt'), '--gen', os.path.join(d, 'gen'), '--raw', os.path.join(d, 'raw'),
                        '--replay', exe, '--rules', part, '--thread', '1', '--top', '3'], capture_output=True, text=True)
    left = l.stdout.splitlines()
    check('what is left: the threads with and without the rules', l.returncode == 0 and any(x.startswith('thread 1:') and 'with the rules' in x for x in left), l.stdout[:400] + l.stderr[-400:])
    k = left.index('The loads that wait (% of what is left, and added up):') if l.returncode == 0 else 0
    check('what is left: the array now, not the list', {x.split()[3] for x in left[k + 1:k + 3]} == {'82000010', '82000018'}, left[k:k + 4])
    check('what is left: its pointer followed back to the array and its step', any('82000014 lwz r6,36(r4)' in x and '<- +36 of' in x and 'lwz r4,0(r8) [step 4 ' in x for x in left), left[-8:])
    p = subprocess.Popen([sys.executable] + r.args[1:-1] + [out + '2'], stdout=subprocess.PIPE, text=True)      # stopped after its first finds
    seen = []
    for l in p.stdout:
        seen.append(l)
        if sum(' % ' in x or x.rstrip().endswith('%') for x in seen) >= 3:
            break
    p.kill()
    p.wait()
    for _ in range(100):      # its replay ends by itself once nobody asks it anything
        try:
            os.rename(exe, exe + '_')
            os.rename(exe + '_', exe)
            os.remove(exe)
            break
        except OSError:
            time.sleep(0.2)
    check('its replay ends too', not os.path.exists(exe))
    part = pa.load_rules(out + '2.part') if os.path.exists(out + '2.part') else {}
    check('stopped half-way: the finds were shown at once, and their rules are there to go on from', len(seen) >= 3 and part and set(part) <= {0x82000000, 0x8200000C, 0x82000024, 0x82000034, 0x82000038, 0x8200003C}, (seen[-1:], part))
    if r.returncode == 0:
        rules = pa.load_rules(out)
        kinds = {at: sorted(k for k, _ in v) for at, v in rules.items()}
        check('rules at the list, the two arrays and the two rounds only', set(rules) - {0x82000034, 0x82000038} == {0x82000000, 0x8200000C, 0x82000024, 0x8200003C}, kinds)
        check('the round by a log, of its pointers or of what is read through them', (kinds.get(0x82000034) == ['log']) != (kinds.get(0x82000038) == ['logat']) and kinds.get(0x8200003C) == ['logat'], kinds)
        check('the chain of three followed to its end', 'path2' in kinds.get(0x82000024, []) and 'via' in kinds[0x82000024] and 'array' in kinds[0x82000024], kinds)
        check('the list: some nodes ahead', all(k == 'lines' and (n[0][0] if isinstance(n[0], tuple) else n[0]) % 1840 == 1460 for k, n in rules.get(0x82000000, [('', [1])])),
              rules.get(0x82000000))
        check('the array and the pointer in its entry', kinds.get(0x8200000C) == ['array', 'via'], kinds)
        share = float([l for l in r.stdout.splitlines() if 'did not see' in l][0].split('see: ')[1].split(' %')[0])
        want = 100 * (save['A'] + save['via'] + 500 + save['log'] + save['logat']) * N / got['none']
        check('on the trace it never saw: what they are worth together (%.0f %%)' % want, share >= want - 3, share)
print('FAIL: ' + ', '.join(bad) if bad else 'PASS')
sys.exit(bool(bad))
