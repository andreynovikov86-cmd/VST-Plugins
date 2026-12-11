#!/bin/bash
# Install only the two verified MixDelay bundles from this trusted release.
set -euo pipefail
package_dir="$(cd "$(dirname "$0")" && pwd)"
destination="${MIXDELAY_INSTALL_ROOT:-$HOME/Library/Audio/Plug-Ins}"
case "$destination" in /*) ;; *) echo "Папка установки должна быть абсолютным путём." >&2; exit 1;; esac
[[ "$destination" != / ]] || exit 1
bundles=(MixDelay.vst3 MixDelay.component)
formats=(VST3 Components)
targets=("$destination/VST3/MixDelay.vst3" "$destination/Components/MixDelay.component")
committing=0
stage=""
check_dir="$(mktemp -d "${TMPDIR:-/tmp}/mixdelay-check.XXXXXX")"
finish() {
  status=$?
  trap - EXIT
  set +e
  preserve=0
  if [[ "$status" != 0 && -n "$stage" && "$committing" == 1 ]]; then
    for i in 1 0; do
      if [[ -e "$stage/old-${bundles[$i]}" ]]; then
        /bin/rm -rf -- "${targets[$i]}"
        if ! /bin/mv "$stage/old-${bundles[$i]}" "${targets[$i]}"; then
          preserve=1
          echo "Не удалось вернуть предыдущую версию. Резервная копия: $stage" >&2
        fi
      elif [[ ! -e "$stage/new-${bundles[$i]}" ]]; then
        /bin/rm -rf -- "${targets[$i]}"
      fi
    done
    echo "Установка не завершена. Исправьте причину ошибки и повторите запуск." >&2
  fi
  if [[ -n "$stage" && "$preserve" == 0 ]]; then /bin/rm -rf -- "$stage"; fi
  /bin/rm -rf -- "$check_dir"
  if [[ -t 0 ]]; then read -r -p "Нажмите Enter, чтобы закрыть окно. " || true; fi
  exit "$status"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
trap 'exit 129' HUP
fail() { echo "$*" >&2; exit 1; }
echo "MixDelay: закройте DAW перед установкой."
[[ -f "$package_dir/PluginChecksums.sha256" ]] || fail "Не найден PluginChecksums.sha256. Распакуйте полный архив доверенного релиза."
for i in 0 1; do
  source_bundle="$package_dir/Plugins/${bundles[$i]}"
  [[ -d "$source_bundle" && ! -L "$source_bundle" ]] || fail "Не найден обычный bundle: $source_bundle"
  [[ -z "$(/usr/bin/find "$source_bundle" -type l -print -quit)" ]] || fail "Неожиданная символическая ссылка внутри bundle."
  [[ ! -L "${targets[$i]}" ]] || fail "В папке назначения символическая ссылка: ${targets[$i]}. Проверьте её вручную."
  /usr/bin/codesign --verify --deep --strict "$source_bundle"
done
# Require manifest coverage for every file we will install, then verify every hash.
while IFS= read -r line || [[ -n "$line" ]]; do
  hash="${line:0:64}"
  name="${line:66}"
  [[ ${#hash} == 64 && "$hash" != *[!0-9a-f]* && "${line:64:2}" == '  ' ]] || fail "Некорректная контрольная сумма."
  case "$name" in Plugins/MixDelay.vst3/*|Plugins/MixDelay.component/*) ;; *) fail "Неожиданный путь в контрольных суммах.";; esac
  case "/$name/" in */../*|*/./*) fail "Некорректный путь в контрольных суммах.";; esac
  printf '%s\n' "$name"
done < "$package_dir/PluginChecksums.sha256" | LC_ALL=C /usr/bin/sort > "$check_dir/expected"
(cd "$package_dir"; /usr/bin/find Plugins/MixDelay.vst3 Plugins/MixDelay.component -type f -print) | LC_ALL=C /usr/bin/sort > "$check_dir/actual"
/usr/bin/cmp -s "$check_dir/expected" "$check_dir/actual" || fail "Состав плагинов не совпадает с релизом."
(cd "$package_dir"; /usr/bin/shasum -a 256 -c PluginChecksums.sha256) > "$check_dir/hashes" || fail "Контрольные суммы не совпадают. Скачайте архив повторно."
/bin/mkdir -p "$destination/VST3" "$destination/Components"
stage="$(mktemp -d "$destination/.mixdelay-install.XXXXXX")"
# Prepare both replacements before touching either installed bundle.
for i in 0 1; do
  incoming="$stage/new-${bundles[$i]}"
  /usr/bin/ditto "$package_dir/Plugins/${bundles[$i]}" "$incoming"
  /usr/bin/codesign --verify --deep --strict "$incoming"
  # Remove only this attribute, only from the verified staged plugin copy.
  /usr/bin/xattr -r -d com.apple.quarantine "$incoming"
  /usr/bin/codesign --verify --deep --strict "$incoming"
done
committing=1
for i in 0 1; do
  if [[ -e "${targets[$i]}" ]]; then
    /bin/mv "${targets[$i]}" "$stage/old-${bundles[$i]}"
  fi
  /bin/mv "$stage/new-${bundles[$i]}" "${targets[$i]}"
  /usr/bin/codesign --verify --deep --strict "${targets[$i]}"
done
echo "MixDelay установлен: VST3 и AU. Предыдущие bundles заменены; пресеты сохранены."
echo "Откройте DAW и обновите список плагинов."
