#!/bin/bash
set -euo pipefail

fail() {
    printf 'MixComp: %s\n' "$1" >&2
    exit 1
}

[[ "$(/usr/bin/uname -s)" == Darwin ]] &&
    [[ "$(/usr/bin/uname -m)" == arm64 || "$(/usr/sbin/sysctl -n hw.optional.arm64 2>/dev/null)" == 1 ]] ||
    fail 'This build requires macOS on Apple Silicon.'

package_dir="$(cd -- "$(dirname -- "$0")" && pwd -P)"
plugin_dir="$HOME/Library/Audio/Plug-Ins"
system_dir=/Library/Audio/Plug-Ins
sources=(VST3/MixComp.vst3 AU/MixComp.component)
paths=(VST3/MixComp.vst3 Components/MixComp.component)
destinations=()
requires_admin=()

at_destination() {
    local index=$1
    shift
    if [[ "${requires_admin[index]}" == yes ]]; then
        /usr/bin/sudo -- "$@"
    else
        "$@"
    fi
}

for index in "${!sources[@]}"; do
    source_bundle="$package_dir/${sources[index]}"
    user_bundle="$plugin_dir/${paths[index]}"
    system_bundle="$system_dir/${paths[index]}"
    [[ -f "$source_bundle/Contents/MacOS/MixComp" ]] ||
        fail "The release archive is incomplete. Missing plug-in at $source_bundle"
    [[ ! -L "$source_bundle" && -z "$(/usr/bin/find "$source_bundle" -type l -print -quit)" ]] ||
        fail "Unexpected symbolic link in $source_bundle"
    /usr/bin/codesign --verify --deep --strict -R='identifier "com.andreynovikov.mixcomp"' "$source_bundle" ||
        fail "Signature verification failed for ${sources[index]}. Download the release again."
    if [[ -e "$system_bundle" || -L "$system_bundle" ]]; then
        [[ ! -e "$user_bundle" && ! -L "$user_bundle" ]] ||
            fail "Two copies of ${paths[index]} are installed. Keep one copy before updating."
        destinations[index]="$system_bundle"
        if [[ -w "${system_bundle%/*}" ]]; then
            requires_admin[index]=no
        else
            requires_admin[index]=yes
        fi
    else
        destinations[index]="$user_bundle"
        requires_admin[index]=no
    fi
done

/bin/mkdir -p "$plugin_dir"
lock_dir="$plugin_dir/.mixcomp-install.lock"
/bin/mkdir "$lock_dir" 2>/dev/null || fail "Could not acquire the installation lock at $lock_dir"

staged_dirs=()
replacing=()
committed=false

cleanup() {
    local status=$? index destination stage
    trap - EXIT
    trap '' HUP INT TERM
    set +e
    for index in "${!staged_dirs[@]}"; do
        stage="${staged_dirs[index]}"
        destination="${destinations[index]}"
        if ! $committed; then
            if [[ "${replacing[index]:-no}" == yes ]] &&
                ! at_destination "$index" /bin/test -e "$stage/${destination##*/}"; then
                at_destination "$index" /bin/mv -h "$destination" "$stage/failed" || {
                    printf 'Could not roll back %s. Staging kept at %s\n' "$destination" "$stage" >&2
                    continue
                }
            fi
            if at_destination "$index" /bin/test -e "$stage/previous" ||
                at_destination "$index" /bin/test -L "$stage/previous"; then
                at_destination "$index" /bin/mv -h "$stage/previous" "$destination" || {
                    printf 'Could not restore %s. Backup kept at %s/previous\n' "$destination" "$stage" >&2
                    continue
                }
            fi
        fi
        at_destination "$index" /bin/rm -rf "$stage"
    done
    /bin/rmdir "$lock_dir"
    exit "$status"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM

if [[ "${requires_admin[0]}" == yes || "${requires_admin[1]}" == yes ]]; then
    printf 'An existing system-wide MixComp requires administrator access to update.\n'
    /usr/bin/sudo -v
fi

for index in "${!sources[@]}"; do
    destination="${destinations[index]}"
    at_destination "$index" /bin/mkdir -p "${destination%/*}"
    stage="$(at_destination "$index" /usr/bin/mktemp -d "${destination%/*}/.mixcomp.XXXXXX")"
    staged_dirs[index]="$stage"
    staged_bundle="$stage/${destination##*/}"
    at_destination "$index" /usr/bin/ditto "$package_dir/${sources[index]}" "$staged_bundle"
    at_destination "$index" /usr/bin/codesign --verify --deep --strict -R='identifier "com.andreynovikov.mixcomp"' "$staged_bundle" ||
        fail "Signature verification failed for ${sources[index]}. Download the release again."
    at_destination "$index" /usr/bin/xattr -rd com.apple.quarantine "$staged_bundle"
done

for index in "${!destinations[@]}"; do
    destination="${destinations[index]}"
    stage="${staged_dirs[index]}"
    if [[ -e "$destination" || -L "$destination" ]]; then
        at_destination "$index" /bin/mv -h "$destination" "$stage/previous"
    fi
    replacing[index]=yes
    at_destination "$index" /bin/mv -h "$stage/${destination##*/}" "$destination"
done

committed=true
printf 'MixComp installed:\n'
printf '%s\n' "${destinations[@]}"
