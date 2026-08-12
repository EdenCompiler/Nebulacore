#!/usr/bin/env bash
set -euo pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

cd "$RAIZ"

"$RAIZ/build.sh"

exec "$RAIZ/build/nebulacore" "$@"
