#!/bin/bash
set -euo pipefail
package_dir="$(cd "$(dirname "$0")" && pwd)"
destination="$HOME/Library/Audio/Plug-Ins"
for kind in VST3 Components; do
  if [[ "$kind" == VST3 ]]; then bundle="MixDelay.vst3"; else bundle="MixDelay.component"; fi
  source_bundle="$package_dir/Plugins/$bundle"
  if [[ ! -d "$source_bundle" ]]; then echo "Не найден $source_bundle"; exit 1; fi
  mkdir -p "$destination/$kind"
  /usr/bin/ditto "$source_bundle" "$destination/$kind/$bundle"
  /usr/bin/codesign --verify --deep --strict "$destination/$kind/$bundle"
done
echo "MixDelay установлен. Откройте DAW и обновите список плагинов."
read -r -p "Нажмите Enter, чтобы закрыть окно. "
