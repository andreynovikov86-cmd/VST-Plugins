#!/bin/bash
set -euo pipefail
project_dir="$(cd "$(dirname "$0")/.." && pwd)"
build_dir="${MIXCOMP_BUILD_DIR:-$project_dir/build}"
cmake_bin="${CMAKE:-cmake}"
args=(-S "$project_dir" -B "$build_dir" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64)
if [[ -n "${MIXCOMP_JUCE_PATH:-}" ]]; then args+=("-DMIXCOMP_JUCE_PATH=$MIXCOMP_JUCE_PATH"); fi
"$cmake_bin" "${args[@]}" "$@"
"$cmake_bin" --build "$build_dir" --config Release --parallel "${MIXCOMP_JOBS:-4}"
"$cmake_bin" -E chdir "$build_dir" "$(dirname "$(command -v "$cmake_bin")")/ctest" --output-on-failure
echo "Plug-ins: $build_dir/MixComp_artefacts/Release"
