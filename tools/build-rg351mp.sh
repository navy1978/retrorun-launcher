#!/bin/sh
# Build against an existing target SDK; all writes stay in the output folder.
set -eu
if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    echo "Usage: $0 <compatible RG351MP toolchain> <pugixml source> [output directory]" >&2
    exit 1
fi
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
sdk_dir=$(CDPATH= cd -- "$1" && pwd)
pugi_dir=$(CDPATH= cd -- "$2" && pwd)
output_dir=${3:-"$project_dir/build/rg351mp"}
mkdir -p "$output_dir"
output_dir=$(CDPATH= cd -- "$output_dir" && pwd)
toolchain="$project_dir/cmake/toolchains/rg351mp.cmake"

cmake -S "$pugi_dir" -B "$output_dir/pugixml-build" \
    -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DRETRORUN_SDK="$sdk_dir" \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTS=OFF \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_PREFIX="$output_dir/deps"
cmake --build "$output_dir/pugixml-build" -j 2
cmake --install "$output_dir/pugixml-build"

cmake -S "$project_dir" -B "$output_dir/launcher-build" \
    -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DRETRORUN_SDK="$sdk_dir" \
    -DRETRORUN_DEPENDENCY_PREFIX="$output_dir/deps" \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build "$output_dir/launcher-build" -j 4
printf 'Built: %s/launcher-build/retrorun-launcher\n' "$output_dir"
