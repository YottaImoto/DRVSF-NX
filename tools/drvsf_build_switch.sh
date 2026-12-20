#!/usr/bin/env bash
set -euo pipefail

ROOT="/mnt/d/CODE/DriverSF-NX/drvsf-nx"
BUILD_SUBDIR="${BUILD_SUBDIR:-build-switch}"
BUILD_HOST="$HOME/drvsf-nx/$BUILD_SUBDIR"
TOOLS_HOST="$HOME/tools"
PGO_MODE="${PGO_MODE:-}"
OUT_NRO="${OUT_NRO:-drvsf-nx.nro}"
UID_GID="$(id -u):$(id -g)"
mkdir -p "$BUILD_HOST" "$ROOT/out" "$ROOT/out/renut_shader_dump" "$ROOT/app/shaders"

if [ -f "$BUILD_HOST/build.ninja" ] && [ ! -w "$BUILD_HOST/build.ninja" ]; then
  docker run --rm -v "$BUILD_HOST:/build" devkitpro/devkita64:latest chown -R "$UID_GID" /build
fi

CMAKE_COMMON=(
  -DCMAKE_BUILD_TYPE=Release
  -DCMAKE_TOOLCHAIN_FILE=/work/tools/switch/cmake/switch-devkitA64.cmake
  -DREXSDK_DIR=/work/sdk
  -DREXGLUE_SWITCH_NVK=OFF
  -DBANJO_DEKO3D_SPIRV_CROSS=/tools/spirv-cross-build/spirv-cross
  -DBANJO_DEKO3D_UAM=/tools/uam
  -DRENUT_TOML_CHECK=OFF
  -DSASRT_HOT_IN_PLACE=ON
  -DSASRT_HOT_LR_ELIDE=ON
  -DBANJO_GEN_LR_MOVES_ELIDE=ON
  -DBANJO_GEN_NV_SAVES_ELIDE=ON
  -DBANJO_GEN_BACK_CHAIN_ELIDE=ON
  -DBANJO_SWITCH_LTO=ON
  -DBANJO_SWITCH_LTO_JOBS=4
  -DBANJO_SWITCH_IPA_PTA=ON
  -DBANJO_SWITCH_SDK_OPT=ON
  -DBANJO_SWITCH_SDK_OBJECT_OPT=ON
  -DSSASR_NO_AB=ON
  -DREX_THREADING_HORIZON_WAITS=ON
  -DBANJO_GENERATED_NO_TRAPPING_MATH=ON
  -DBLUR_NEAR_EXACT=ON
  -DSSASR_NO_THREADSAFE_STATICS_MORE=ON
)

if [ -n "$PGO_MODE" ]; then
  CMAKE_COMMON+=(-DBANJO_PGO="$PGO_MODE")
fi

# 1. Configure / refresh CMake flags inside Docker
docker run --rm \
  --user "$UID_GID" \
  -v "$ROOT:/work" \
  -v "$BUILD_HOST:/build" \
  -v "$TOOLS_HOST:/tools:ro" \
  -w /work \
  devkitpro/devkita64:latest \
  cmake -S /work/app -B /build -G Ninja "${CMAKE_COMMON[@]}"

# 2. Pre-generate host shaders on WSL Ubuntu (glibc 2.38) and stub their Ninja rules
if grep -qE 'glslangValidator|dxc-linux|deko3d_host_shader\.py' "$BUILD_HOST/build.ninja"; then
  python3 "$ROOT/tools/drvsf_pregen_host_shaders.py" "$BUILD_HOST"
  python3 - "$BUILD_HOST/build.ninja" <<'PY'
import sys
p = sys.argv[1]
lines = open(p, encoding='utf-8').read().splitlines()
out, n = [], 0
for line in lines:
    if line.startswith('  COMMAND = ') and any(k in line for k in ('glslangValidator', 'dxc-linux', 'deko3d_host_shader.py')):
        out.append('  COMMAND = true')
        n += 1
    else:
        out.append(line)
open(p, 'w', encoding='utf-8').write('\n'.join(out) + '\n')
print(f'Patched {n} pre-generated host shader rules in build.ninja')
PY
fi

echo "generated-shaders: $(ls "$BUILD_HOST/generated-shaders" 2>/dev/null | wc -l), host_shaders: $(ls "$BUILD_HOST/renut_gpu/host_shaders" 2>/dev/null | wc -l)"

# 3. Build NRO inside Docker
docker run --rm \
  --user "$UID_GID" \
  -v "$ROOT:/work" \
  -v "$BUILD_HOST:/build" \
  -v "$TOOLS_HOST:/tools:ro" \
  -w /work \
  -e OUT_NRO="$OUT_NRO" \
  devkitpro/devkita64:latest \
  bash -c '
    set -euo pipefail
    cmake --build /build -j$(nproc)
    cp -v /build/renut.nro "/work/out/$OUT_NRO"
    ls -lh "/work/out/$OUT_NRO"
  '
