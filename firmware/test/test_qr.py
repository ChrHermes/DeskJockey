"""Optional optical roundtrip. Run with uv run --script firmware/test/test_qr.py."""
# /// script
# requires-python = ">=3.10"
# dependencies = ["numpy", "segno", "zxing-cpp"]
# ///
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
import segno
import zxingcpp

# Feed synthetic modules into the firmware rasterizer. The ESP encoder and
# the physical panel are checked separately with the camera on real hardware.
source = r"""
#include "net/qr_matrix.h"
#include "net/setup_flow.h"
#include <iostream>
#include <string>
using namespace deskjockey;
int main() {
  std::cout << DEVICE_URL << '\n'
            << wifiPayload(std::string("DeskJockey-abcd-12"), std::string("0123456789ab"))
            << '\n' << std::flush;
  int n;
  while (std::cin >> n) {
    QrMatrix qr;
    qr.capture(n, [](int, int) { char bit; std::cin >> bit; return bit == '1'; });
    char pixels[168][168] = {};
    qr.draw([&](int x, int y, int size) {
      for (int j = y; j < y + size; ++j)
        for (int i = x; i < x + size; ++i)
          pixels[j][i] = 1;
    });
    std::cout.write(&pixels[0][0], sizeof pixels).flush();
  }
}
"""
with TemporaryDirectory() as tmp:
    exe = Path(tmp) / "qr"
    subprocess.run(["c++", "-std=c++17", "-I", str(Path(__file__).resolve().parents[1] / "include"),
                    "-x", "c++", "-", "-o", str(exe)], input=source.encode(), check=True)
    with subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        auth, wifi = [proc.stdout.readline().decode().strip() for _ in range(2)]
        assert auth == "https://auth.openai.com/codex/device"
        for payload in (auth, wifi, "https://192.168.4.1", "https://deskjockey.local"):
            qr = segno.make_qr(payload, error="M", boost_error=False)
            n = len(qr.matrix)
            assert n <= 37
            bits = "".join(str(bit) for row in qr.matrix for bit in row)
            proc.stdin.write(f"{n} {bits}".encode())
            proc.stdin.flush()
            frame = np.frombuffer(proc.stdout.read(168**2), np.uint8).reshape((168, 168))
            result = zxingcpp.read_barcode(255 - frame * 255)
            assert result and result.text == payload
            print(f"Decoded {n}x{n} modules in 168x168 pixels")
