#!/bin/sh
# Builds and runs the two host tests (see README.md). Nothing is uploaded and no board is needed.
# Needs: arduino-cli with the arduino:avr core and the Servo library, a C++17 compiler, python3.
# CXX = the compiler (default c++). OUT = where the built files go (default: a new temp folder).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
OUT=${OUT:-$(mktemp -d)}
CXX=${CXX:-c++}

echo "== Uno sketch simulation =="
arduino-cli compile --fqbn arduino:avr:uno --preprocess "$REPO/car_control" > "$OUT/car_control.cpp"
"$CXX" -std=c++17 -w -I"$HERE/uno/stub" -I"$REPO/car_control" -DSKETCH="\"$OUT/car_control.cpp\"" \
  "$HERE/uno/main.cpp" "$REPO/car_control/Ultrasound.cpp" -o "$OUT/uno_sim"
"$OUT/uno_sim"

echo "== Module decision-code test =="
python3 "$HERE/module/extract.py" "$REPO/robot_wifi/robot_wifi.ino" "$OUT/module.inc"
"$CXX" -std=c++17 -w -I"$HERE/module" -DEXTRACTED="\"$OUT/module.inc\"" "$HERE/module/main.cpp" -o "$OUT/module_test"
"$OUT/module_test"
