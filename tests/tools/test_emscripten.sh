#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
jobs=${JH_EMSCRIPTEN_JOBS:-4}
gherkin_stack_size=${JH_GHERKIN_WASM_STACK_SIZE:-4MB}
cd "${repo_root}"

emcmake cmake -S . -B build-emscripten \
    -DCMAKE_BUILD_TYPE=Debug \
    -DJH_ENABLE_TESTING=ON \
    -DJH_TOOLKIT_COMPONENTS=base,jh-test-enabled \
    "-DJH_GHERKIN_WASM_STACK_SIZE=${gherkin_stack_size}" \
    '-DCMAKE_CXX_FLAGS=-pthread -fwasm-exceptions' \
    '-DCMAKE_EXE_LINKER_FLAGS=-pthread -fwasm-exceptions -sPTHREAD_POOL_SIZE=8 -sNODERAWFS=1 -sINITIAL_MEMORY=64MB' \
    -DCMAKE_CROSSCOMPILING_EMULATOR=node

cmake --build build-emscripten --parallel "${jobs}"

ctest --test-dir build-emscripten --output-on-failure --timeout 90
