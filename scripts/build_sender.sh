#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${ROOT}/build"
DAHENG_ROOT="${DAHENG_ROOT:-}"

args=(-S "${ROOT}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release)
[[ -n "${DAHENG_ROOT}" ]] && args+=(-DDAHENG_ROOT="${DAHENG_ROOT}")
cmake "${args[@]}"
cmake --build "${BUILD_DIR}" -j"$(nproc)"
ctest --test-dir "${BUILD_DIR}" --output-on-failure

mkdir -p "${ROOT}/bin"
cp -a "${BUILD_DIR}/rmcc_sniper_ef_sender" "${ROOT}/bin/"
cp -a "${BUILD_DIR}/librmcc_sniper_ef.so" "${ROOT}/bin/"
if [[ -x "${BUILD_DIR}/rmcc_sniper_ef_camera" ]]; then
  cp -a "${BUILD_DIR}/rmcc_sniper_ef_camera" "${ROOT}/bin/"
fi
