#!/bin/bash
# Compatibility name for earlier packages and documentation.
set -euo pipefail
exec /bin/bash "$(cd "$(dirname "$0")" && pwd)/Install.command" "$@"
