#!/usr/bin/env bash
set -euo pipefail

ROOT="/mnt/d/CODE/DriverSF-NX/drvsf-nx"
HOST_BUILD="$HOME/drvsf-nx/out/host"
REXGLUE="$ROOT/sdk/out/linux-amd64/rexglue"

if [ ! -x "$REXGLUE" ]; then
  echo "=== Building rexglue host tool (clang-20) ==="
  rm -rf "$HOST_BUILD"
  mkdir -p "$HOST_BUILD"
  cmake -S "$ROOT/sdk" -B "$HOST_BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=/usr/bin/clang-20 \
    -DCMAKE_CXX_COMPILER=/usr/bin/clang++-20 \
    -DCMAKE_C_FLAGS="-march=x86-64-v2" \
    -DCMAKE_CXX_FLAGS="-march=x86-64-v2" \
    -DREXGLUE_BUILD_CODEGEN=ON \
    -DREXGLUE_BUILD_TESTS=OFF
  cmake --build "$HOST_BUILD" --target rexglue -j"$(nproc)"
fi

echo "=== Running rexglue codegen ==="
mkdir -p "$ROOT/out"
export REXGLUE_DUMP_IMAGE="$ROOT/out/renut_image.bin"
cd "$ROOT/app"
"$REXGLUE" codegen renut_manifest.toml > "$ROOT/out/codegen.log" 2>&1
tail -n 15 "$ROOT/out/codegen.log"
ls -lh "$ROOT/out/renut_image.bin"
