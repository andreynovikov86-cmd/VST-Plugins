#!/bin/bash
set -euo pipefail
project_dir="$(cd "$(dirname "$0")/.." && pwd)"
cmake_bin="$(command -v "${CMAKE:-cmake}")"
juce_dir="${MIXDELAY_JUCE_PATH:-$project_dir/third_party/JUCE}"
if [[ ! -f "$juce_dir/CMakeLists.txt" && ! -f "$project_dir/third_party/JUCE.tar.gz" && ! -f "$project_dir/../third_party/JUCE/CMakeLists.txt" ]]; then
  mkdir -p "$project_dir/third_party"
  archive="$project_dir/third_party/JUCE.tar.gz"
  curl --fail --location --retry 3 'https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.3.tar.gz' -o "$archive"
  echo "a81e5508b8a0efa483917794ebeaff56aed3075730c405a947734413f40c1aba  $archive" | shasum -a 256 -c -
fi
if [[ ! -f "$juce_dir/CMakeLists.txt" && -f "$project_dir/third_party/JUCE.tar.gz" ]]; then
  mkdir -p "$juce_dir"
  tar -xzf "$project_dir/third_party/JUCE.tar.gz" -C "$juce_dir" --strip-components=1
fi
if [[ ! -f "$juce_dir/CMakeLists.txt" ]]; then juce_dir="$project_dir/../third_party/JUCE"; fi
"$cmake_bin" -S "$project_dir" -B "$project_dir/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DMIXDELAY_JUCE_PATH="$juce_dir"
"$cmake_bin" --build "$project_dir/build" --parallel "${MIXDELAY_JOBS:-3}"
# Incremental links can leave stale resource seals in existing AU/app bundles.
# Re-seal the completed deliverables after every target has finished linking.
if [[ "$(uname)" == "Darwin" ]]; then
  for bundle in "$project_dir/build/MixDelay_artefacts/Release/VST3/MixDelay.vst3" \
                "$project_dir/build/MixDelay_artefacts/Release/AU/MixDelay.component" \
                "$project_dir/build/MixDelay_artefacts/Release/Standalone/MixDelay.app"; do
    /usr/bin/strip -x "$bundle/Contents/MacOS/MixDelay"
    codesign --force --deep --sign - "$bundle"
    codesign --verify --deep --strict "$bundle"
  done
fi
"$cmake_bin" -E chdir "$project_dir/build" "$(dirname "$cmake_bin")/ctest" --output-on-failure
