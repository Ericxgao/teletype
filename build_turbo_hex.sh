#!/usr/bin/env bash
set -euo pipefail

# Use absolute path for Docker if not in PATH
DOCKER_BIN="/Applications/Docker.app/Contents/Resources/bin/docker"
if ! command -v docker &> /dev/null; then
    alias docker="$DOCKER_BIN"
fi

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
IMAGE_NAME="teletype-turbo-build"
OUT_HEX="$ROOT_DIR/module/teletype.hex"

cd "$ROOT_DIR"

echo "[turbo] building docker image: $IMAGE_NAME"
"$DOCKER_BIN" build -f Dockerfile.turbo -t "$IMAGE_NAME" .

echo "[turbo] compiling firmware in container"
# NOTE: The image ENTRYPOINT is [/bin/bash -c], so pass the command string directly
# (do NOT wrap in 'bash -lc' or it becomes: /bin/bash -c bash -lc "..." which is a no-op)
"$DOCKER_BIN" run --rm \
  -v "$ROOT_DIR":/target \
  -w /target/module \
  "$IMAGE_NAME" \
  "make clean && make"

if [[ ! -f "$OUT_HEX" ]]; then
  echo "[turbo] ERROR: expected hex not found at $OUT_HEX" >&2
  exit 1
fi

echo "[turbo] done: $OUT_HEX"
