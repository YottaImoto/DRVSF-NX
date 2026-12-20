#!/usr/bin/env bash
set -euo pipefail

ROOT="/mnt/d/CODE/DriverSF-NX/drvsf-nx"
DEKO_SRC="/mnt/d/CODE/DriverSF-NX/out/deko_d2ezvj95"
PC_STAGE="$HOME/drvsf-nx/out/pc-me/renut_gpu"
OUT_SWITCH="$ROOT/app/out/renut_switch"

mkdir -p "$OUT_SWITCH" "$PC_STAGE"

echo "=== [1/2] Package GLSL for Switch (deko3d_shader_package.py --raw) ==="
python3 "$ROOT/tools/deko3d_shader_package.py" \
    --glsl "$DEKO_SRC/glsl_opt" \
    --out "$OUT_SWITCH" \
    --raw

echo "=== [2/2] Generate shader_cache_switch.cpp + spirv_cache.zst ==="
cp -f "$DEKO_SRC/cache.cpp" "$PC_STAGE/shader_cache.cpp"
sed -i 's|D:/|/mnt/d/|g' "$PC_STAGE/shader_cache.cpp"
cp -f "$DEKO_SRC/cache.cpp.spirv.zst" "$PC_STAGE/shader_cache.cpp.spirv.zst"
python3 "$ROOT/tools/renut_switch_shader_cache.py" --pc "$HOME/drvsf-nx/out/pc-me"

python3 - <<'PY'
import re, os
out_switch = '/mnt/d/CODE/DriverSF-NX/drvsf-nx/app/out/renut_switch'
for fname, target in [
    ('shader_cache_switch.cpp', '/work/app/out/renut_switch/spirv_cache.zst'),
    ('deko3d_glsl_switch.cpp', '/work/app/out/renut_switch/deko3d_glsl.bin'),
]:
    p = os.path.join(out_switch, fname)
    txt = open(p, encoding='utf-8').read()
    new_txt = re.sub(r'\.incbin \\"[^"]+\\"', f'.incbin \\"{target}\\"', txt)
    assert target in new_txt, f'Failed to rewrite .incbin in {fname}'
    open(p, 'w', encoding='utf-8').write(new_txt)
    print(f'Patched .incbin in {fname} -> {target}')
PY

ls -lh "$OUT_SWITCH"
