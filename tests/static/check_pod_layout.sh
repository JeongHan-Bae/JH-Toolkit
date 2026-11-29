#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 3 ]]; then
    echo "usage: $0 GCC_COMPILER CLANG_COMPILER OUTPUT_DIR" >&2
    exit 2
fi

gcc_compiler=$1
clang_compiler=$2
output_dir=$3
source_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
mkdir -p "$output_dir"

"$gcc_compiler" -std=c++20 -DJH_POD_LAYOUT_MANIFEST=1 -Wall -Wextra -Werror -pedantic \
    -I"$source_dir/include" "$source_dir/tests/static/pod_layout_manifest.cpp" \
    -o "$output_dir/pod-layout-gcc"
"$clang_compiler" -std=c++20 -stdlib=libc++ -DJH_POD_LAYOUT_MANIFEST=1 -Wall -Wextra -Werror -pedantic \
    -I"$source_dir/include" "$source_dir/tests/static/pod_layout_manifest.cpp" \
    -o "$output_dir/pod-layout-clang"

"$output_dir/pod-layout-gcc" > "$output_dir/pod-layout-gcc.txt"
"$output_dir/pod-layout-clang" > "$output_dir/pod-layout-clang.txt"
diff -u "$output_dir/pod-layout-gcc.txt" "$output_dir/pod-layout-clang.txt"
echo "POD layout manifests match across GCC/libstdc++ and LLVM Clang/libc++."
