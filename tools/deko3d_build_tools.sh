#!/usr/bin/env bash
# banjo-nx (deko3d renderer, docs/deko3d-renderer.md): the PC tools the deko3d shader chain needs, built into
# out/deko3d_tools: SPIRV-Cross (from UnleashedRecomp-NX's MoltenVK copy, Apache-2.0; a PC tool only) and uam
# (app/thirdparty/uam, SwitchWakerHD's patched 1.1.0) with devkitPro's MSYS2 clang (MinGW).
#   bash tools/deko3d_build_tools.sh [SPIRV-Cross source]
# NCAA 2014-nx (2026-12-03): without devkitPro's clang64, the MinGW GCC of MINGW_BIN (default /c/msys64/mingw64/bin);
# without a SPIRV-Cross source, the prebuilt spirv-cross.exe of SPIRV_CROSS_EXE (default: the one RenderDoc ships).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SPIRV_CROSS_SRC="${1:-/c/devkitPro/UnleashedRecomp-NX/thirdparty/MoltenVK/SPIRV-Cross}"
SPIRV_CROSS_EXE="${SPIRV_CROSS_EXE:-/e/xbox360/RenderDoc_1.46_64/plugins/spirv/spirv-cross.exe}"
OUT="$ROOT/out/deko3d_tools"
if [ -x /c/devkitPro/msys2/clang64/bin/clang.exe ]; then
    export PATH="/c/devkitPro/msys2/clang64/bin:/c/devkitPro/msys2/usr/bin:$PATH"
    CC_NAME=clang CXX_NAME=clang++
else
    export PATH="${MINGW_BIN:-/c/msys64/mingw64/bin}:$PATH"
    CC_NAME=gcc CXX_NAME=g++
fi

mkdir -p "$OUT/spirv-cross-build" "$OUT/uam-build"
if [ -d "$SPIRV_CROSS_SRC" ]; then
    cmake -S "$SPIRV_CROSS_SRC" -B "$OUT/spirv-cross-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=$CC_NAME -DCMAKE_CXX_COMPILER=$CXX_NAME -DSPIRV_CROSS_ENABLE_TESTS=OFF \
        -DSPIRV_CROSS_SHARED=OFF -DSPIRV_CROSS_ENABLE_C_API=OFF -DCMAKE_EXE_LINKER_FLAGS=-static
    ninja -C "$OUT/spirv-cross-build" spirv-cross
else
    cp "$SPIRV_CROSS_EXE" "$OUT/spirv-cross-build/spirv-cross.exe"
fi
cmake -S "$ROOT/app/thirdparty/uam" -B "$OUT/uam-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=$CC_NAME -DCMAKE_CXX_COMPILER=$CXX_NAME -DCMAKE_EXE_LINKER_FLAGS=-static
ninja -C "$OUT/uam-build" -j "${JOBS:-8}" uam_tool
"$OUT/uam-build/uam.exe" --version
