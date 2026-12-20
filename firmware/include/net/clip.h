#pragma once
#include <stdint.h>

// 120 x 86 indexed sprite. The same geometry runs on the display and in host tests.
namespace retro {
template<class Pixel> void clip(Pixel put) {
  auto dot = [&](int x, int y, int r, int color) {
    for (int j = -r; j <= r; ++j)
      for (int i = -r; i <= r; ++i)
        if (i*i + j*j <= r*r + r/2)
          put(x+i, y+j, color);
  };
  // Shadow and folded, ruled stationery.
  for (int j = -8; j <= 8; ++j)
    for (int i = -36; i <= 36; ++i)
      if (i*i + j*j*20 < 1300)
        put(62+i, 75+j, (i+j)&1 ? 1 : 2);
  for (int j = 0; j < 46; ++j) {
    int x = 70 - j/2 - j*j*j/2300;
    int width = 43 + j/4;
    for (int i = 0; i < width; ++i) {
      int y = 33 + j*4/5 + i*(j+10)/210;
      int col = i == 0 || j == 0 || j == 45 || i == width-1 ? 3 :
                j%6 == 0 ? 4 : (i+j)%7 == 0 ? 5 : 6;
      put(x+i, y, col);
      if (j > 33) put(x+i, y+1, col);
    }
  }
  // Draw the edge, metal and glint along the same bent wire.
  static const int8_t path[][2] = {
    {44,33},{40,58},{41,65},{44,70},{49,74},{56,75},{62,73},{67,68},
    {69,62},{73,20},{72,13},{69,8},{64,5},{58,5},{53,8},{50,13},
    {48,20},{46,52},{47,57},{50,60},{54,61},{58,59},{60,55},{63,37}
  };
  for (int layer = 0; layer < 4; ++layer) {
    int dx = layer == 0 ? 2 : layer == 3 ? -1 : 0;
    int dy = layer == 0 ? 2 : 0;
    for (unsigned k = 1; k < sizeof(path)/sizeof(path[0]); ++k) {
      int x = path[k-1][0], y = path[k-1][1];
      int vx = path[k][0]-x, vy = path[k][1]-y;
      int n = (vx<0?-vx:vx) + (vy<0?-vy:vy);
      for (int t = 0; t <= n; ++t)
        dot(x+dx+vx*t/n, y+dy+vy*t/n, layer<2 ? 3 : layer==2 ? 2 : 0,
            layer==0 ? 2 : layer==1 ? 7 : layer==2 ? 8 : 9);
    }
  }
  for (int eye = 0; eye < 2; ++eye) {
    int x = 45+19*eye, y = 26+5*eye;
    dot(x+1,y+1,8,2);
    dot(x,y,8,7);
    dot(x,y,7,9);
    dot(x,y-1,6,10);
    dot(x+1,y,4,11);
    dot(x,y-2,1,10);
    for (int i = -8; i <= 8; ++i)
      dot(x+i,y-12+i*i/22+(eye?i:-i)/4,1,11);
  }
}
} // namespace retro
