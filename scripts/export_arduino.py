"""One firmware source; reproducible Arduino IDE 2 sketch export."""

import argparse, shutil
from pathlib import Path

root = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument("--profile", choices=["ili9341", "st7789"], default="ili9341")
p.add_argument("--standalone",action="store_true",help="Native HTTPS setup and direct provider; requires locally generated TLS identity")
a = p.parse_args()
out = root / "firmware/arduino-export/DeskJockey"
out.mkdir(parents=True, exist_ok=True)
(out / "DeskJockey.ino").write_text(
    "// DeskJockey DJ-28. Generated from firmware/src; do not edit.\n"
)
shutil.copyfile(root / "firmware/src/main.cpp", out / "deskjockey.cpp")
for header in ["logic.h", "panel.h", "snapshot.h", "time_logic.h", "render_clock.h"]:
    shutil.copyfile(root / "firmware/include" / header, out / header)
(out / "net").mkdir(exist_ok=True)
shutil.copytree(root / "firmware/include/net",out / "net",dirs_exist_ok=True)
(out / "src/net").mkdir(parents=True,exist_ok=True)
shutil.copyfile(root / "firmware/src/net/standalone.cpp",out / "src/net/standalone.cpp")
if a.standalone:
    identity=root / "firmware/include/device_secrets.local.h"
    if not identity.exists():raise SystemExit("Run scripts/prepare_device_tls.py first")
    shutil.copyfile(identity,out / identity.name)
    (out / identity.name).chmod(0o600)
local = root / "firmware/include/config.local.h"
if local.exists():
    shutil.copyfile(local, out / local.name)
else:
    (out / "config.local.h").unlink(missing_ok=True)
config = [
    "#pragma once",
    "#define USER_SETUP_LOADED",
    "#define LOAD_GLCD",
    "#define LOAD_FONT2",
    "#define LOAD_FONT4",
    "#define TFT_MISO 12",
    "#define TFT_MOSI 13",
    "#define TFT_SCLK 14",
    "#define TFT_CS 15",
    "#define TFT_DC 2",
    "#define TFT_RST -1",
    "#define USE_HSPI_PORT",
    "#define SPI_FREQUENCY 27000000",
]
config += (
    ["#define ILI9341_DRIVER", "#define DJ_PROFILE 0"]
    if a.profile == "ili9341"
    else [
        "#define ST7789_DRIVER",
        "#define TFT_WIDTH 240",
        "#define TFT_HEIGHT 320",
        "#define TFT_INVERSION_ON",
        "#define DJ_PROFILE 1",
    ]
)
if a.standalone:config += ["#define DJ_STANDALONE 1"]
(out / "display_config.h").write_text("\n".join(config) + "\n")
# Arduino-ESP32 2.0.17 includes sketch-local build_opt.h in EVERY C++ recipe.
(out / "build_opt.h").write_text('-I"'+str(out)+'" -include "' + str(out / "display_config.h") + '"\n')
print(out)
