#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p dist build
# Native C++ generator produces the complete static HTML UI.
${CXX:-g++} -std=c++17 -O2 src/app.cpp -o build/planner
build/planner --page > dist/index.html
cp web/{style.css,bridge.js,worker.js} dist/
# Browser C++ engine: dedicated Worker, no shared memory or special headers.
em++ -std=c++17 -O2 -fexceptions src/app.cpp --no-entry \
  -sMODULARIZE=1 -sEXPORT_NAME=createPlanner -sENVIRONMENT=worker,node \
  -sEXPORTED_FUNCTIONS='["_planner_preview","_planner_solve"]' \
  -sEXPORTED_RUNTIME_METHODS='["ccall"]' -sALLOW_MEMORY_GROWTH=1 \
  -sINITIAL_MEMORY=33554432 -sMAXIMUM_MEMORY=536870912 -o dist/planner.js
