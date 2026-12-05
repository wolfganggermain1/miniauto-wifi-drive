#!/bin/bash
# Build CarLink.app (Bluetooth bridge for the control panel). Run it with:
#   open -W -o "$PWD/carlink.log" --stderr "$PWD/carlink.log" CarLink.app
# The first run asks for Bluetooth permission. Rebuilding may ask again.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p CarLink.app/Contents/MacOS
swiftc -O CarLink.swift -o CarLink.app/Contents/MacOS/CarLink
cat > CarLink.app/Contents/Info.plist <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.wg.carlink</string>
<key>CFBundleName</key><string>CarLink</string>
<key>CFBundleExecutable</key><string>CarLink</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSUIElement</key><true/>
<key>NSBluetoothAlwaysUsageDescription</key><string>Connects to the miniAuto robot car's Bluetooth radio so the control panel can drive it.</string>
</dict></plist>
PLIST
codesign -s - --force CarLink.app
echo "built CarLink.app"
