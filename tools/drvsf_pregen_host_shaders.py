#!/usr/bin/env python3
"""Pre-generates all host shader headers (.inc, .spirv.h, .deko3d.h) from
~/drvsf-nx/build-switch/build.ninja using WSL Ubuntu's glibc 2.38 tools
(dxc-linux, spirv-cross, uam, glslangValidator) so Docker (Debian Bookworm,
glibc 2.36) can build the Switch NRO without running glibc 2.38 host binaries.
"""
import concurrent.futures
import os
import subprocess
import sys

HOME = os.path.expanduser('~')
BUILD = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HOME, 'drvsf-nx', 'build-switch')
WORK = '/mnt/d/CODE/DriverSF-NX/drvsf-nx'
TOOLS = os.path.join(HOME, 'tools')
GLSLANG = os.path.join(HOME, 'f3nx', 'out', 'glslang', 'StandAlone', 'glslangValidator')

ninja_path = os.path.join(BUILD, 'build.ninja')
lines = open(ninja_path, encoding='utf-8').read().splitlines()

cmds = []
for line in lines:
    if not line.startswith('  COMMAND = '):
        continue
    cmd = line[len('  COMMAND = '):]
    if any(k in cmd for k in ('glslangValidator', 'dxc-linux', 'deko3d_host_shader.py')):
        c = cmd
        c = c.replace('/work/app/../out/glslang/StandAlone/glslangValidator.exe', GLSLANG)
        c = c.replace('/work', WORK)
        c = c.replace('/build', BUILD)
        c = c.replace(' /tools/uam', f' {os.path.join(HOME, "drvsf-nx", "out", "uam-build", "uam")}')
        c = c.replace(' /tools/', f' {TOOLS}/')
        c = c.replace('/usr/bin/cmake', 'cmake')
        c = c.replace('/usr/bin/python3', 'python3')
        c = c.replace('--dxc env LD_LIBRARY_PATH=' + WORK + '/app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/lib/x64 ', '--dxc ')
        c = 'export LD_LIBRARY_PATH=' + WORK + '/app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/lib/x64; ' + c
        cmds.append(c)

print(f'Pre-generating {len(cmds)} host shader outputs in {BUILD}...')

def run_one(c):
    r = subprocess.run(['bash', '-c', c], capture_output=True, text=True)
    return r.returncode, c, r.stdout, r.stderr

failed = 0
with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:
    for rc, c, out, err in ex.map(run_one, cmds):
        if rc != 0:
            failed += 1
            print(f'FAILED ({rc}): {c}\n{out}\n{err}', file=sys.stderr)

if failed:
    sys.exit(f'{failed}/{len(cmds)} host shaders failed')
print(f'OK: {len(cmds)}/{len(cmds)} host shaders generated cleanly!')
