#!/bin/bash
# Start the robot control panel and open it in your browser.
set -euo pipefail
cd "$(dirname "$0")"
if [ ! -x .venv/bin/python ]; then
  echo "First run: installing pyserial..."
  python3 -m venv .venv && .venv/bin/pip -q install pyserial
fi
( sleep 1.5; open "http://127.0.0.1:8765" ) &
exec .venv/bin/python server.py
