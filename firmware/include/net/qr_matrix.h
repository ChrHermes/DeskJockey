#pragma once
#include <stdint.h>
namespace deskjockey {
// Version 5 or smaller, centered on a white square with a 4-module quiet zone.
struct QrMatrix {
  static constexpr int extent = 168, maxSide = 37;
  uint8_t rows[maxSide][5] = {};
  int side = 0;
  template<class Read> void capture(int n, Read read) {
    *this = QrMatrix{};
    if (n < 21 || n > maxSide)
      return;
    side = n;
    for (int y = 0; y < n; ++y)
      for (int x = 0; x < n; ++x)
        if (read(x, y))
          rows[y][x / 8] |= 1U << (x % 8);
  }
  template<class Draw> void draw(Draw square) const {
    if (!side)
      return;
    int scale = extent / (side + 8);
    int margin = (extent - scale * side) / 2;
    for (int y = 0; y < side; ++y)
      for (int x = 0; x < side; ++x)
        if (rows[y][x / 8] & (1U << (x % 8)))
          square(margin + scale * x, margin + scale * y, scale);
  }
};
} // namespace deskjockey
