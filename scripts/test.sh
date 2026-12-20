#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
if [ ! -f "firmware/.pio/libdeps/dj28-ili9341/ArduinoJson/src/ArduinoJson.h" ]; then
  .venv/bin/pio pkg install -d firmware -e dj28-ili9341
fi
PYTHONPATH=bridge .venv/bin/python -m pytest bridge/tests -q
mkdir -p .build
c++ -std=c++17 -Ifirmware/include -I"firmware/.pio/libdeps/dj28-ili9341/ArduinoJson/src" firmware/test/test_logic.cpp -o .build/test-logic
.build/test-logic contracts/fixtures/*.json

c++ -std=c++17 -Ifirmware/include -I"firmware/.pio/libdeps/dj28-ili9341/ArduinoJson/src" firmware/test/test_direct.cpp -o .build/test-direct
.build/test-direct
node firmware/test/test_web_transport.cjs

libs=firmware/.pio/libdeps/dj28-ili9341
c++ -std=c++17 -Ifirmware/include -I"$libs/TFT_eSPI/Fonts" -I"$libs/ArduinoJson/src" firmware/test/test_panel.cpp -o .build/test-panel
.build/test-panel
