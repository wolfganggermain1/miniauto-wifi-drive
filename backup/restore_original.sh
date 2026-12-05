#!/bin/bash
# Restore the Hiwonder AI module (ESP32-S3) to exactly how it came out of the box.
# Usage: plug the AI module into the Mac with USB-C, then run:  ./restore_original.sh
set -euo pipefail
cd "$(dirname "$0")"

IMAGE="original_full_flash.bin"
EXPECTED_SHA="eaab61a78fe53b24d3ba18f60853efe26097de0a9d48df8600b2519184567235"

echo "Checking backup file..."
ACTUAL_SHA=$(shasum -a 256 "$IMAGE" | awk '{print $1}')
if [ "$ACTUAL_SHA" != "$EXPECTED_SHA" ]; then
  echo "STOP: $IMAGE is damaged or not the original backup (checksum mismatch)."; exit 1
fi

PORT=$(ls /dev/cu.usbmodem* 2>/dev/null | head -1 || true)
if [ -z "$PORT" ]; then
  echo "STOP: AI module not found. Plug it in with a USB-C data cable and try again."; exit 1
fi

if [ ! -x .venv/bin/esptool ]; then
  echo "Installing esptool (one time only)..."
  python3 -m venv .venv && .venv/bin/pip -q install esptool
fi

echo "Writing original firmware to $PORT (about 1-2 minutes)..."
.venv/bin/esptool -p "$PORT" -b 921600 write-flash --flash-mode keep --flash-size keep 0x0 "$IMAGE"
echo "Done. The module is back to its original state and will restart."
