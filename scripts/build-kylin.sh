#!/usr/bin/env bash
# 秒览 · 麒麟本机构建（Linux / Ubuntu 20.04 或麒麟 V10）
# 用法：bash scripts/build-kylin.sh
# 依赖：build-essential cmake pkg-config qtbase5-dev python3
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$ROOT/build"

python3 "$ROOT/scripts/check-source-limits.py"
python3 "$ROOT/scripts/check-includes.py"

cmake -S "$ROOT" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j"$(nproc)"
(cd "$BUILD_DIR" && ctest --output-on-failure)
(cd "$BUILD_DIR" && cpack -G DEB)
ls -lh "$BUILD_DIR"/*.deb
