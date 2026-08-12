#!/usr/bin/env bash
set -euo pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

cd "$RAIZ"

make generate-assets
make generate-sounds
mkdir -p "$RAIZ/build"

exec make build/nebulacore
