#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
${CXX:-g++} -std=c++17 -O2 src/tests.cpp -o build/tests
build/tests
node --check web/bridge.js
node --check web/worker.js
if [[ -f dist/planner.wasm ]]; then node test_wasm.cjs; fi
