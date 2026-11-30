#include <cstdint>
#include <vector>

#include "check.h"
#include "core/aspect_fit.h"
#include "core/plane_rotate.h"

using namespace backhaul;
using Bytes = std::vector<std::uint8_t>;

namespace {

// A plane whose every unit is different (as far as bytes allow), so a wrong move shows.
Bytes pattern(int w, int h, int unit, int stride, std::uint8_t pad) {
  Bytes b(static_cast<std::size_t>(stride) * static_cast<std::size_t>(h), pad);
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w * unit; ++x) {
      b[static_cast<std::size_t>(y * stride + x)] = static_cast<std::uint8_t>((y * 31 + x * 7 + 1) & 0xFF);
    }
  }
  return b;
}

Bytes turn(const Bytes& in, int stride, int w, int h, int unit, Rotation r, int* outW = nullptr, int* outH = nullptr) {
  const int ow = rotatedWidth(w, h, r);
  const int oh = rotatedHeight(w, h, r);
  if (outW != nullptr) *outW = ow;
  if (outH != nullptr) *outH = oh;
  Bytes out(static_cast<std::size_t>(ow * unit) * static_cast<std::size_t>(oh), 0);
  CHECK(rotatePlane(in.data(), stride, w, h, unit, r, out.data(), ow * unit));
  return out;
}

}  // namespace

void testPlaneRotate() {
  const double eps = 1e-9;

  {  // every pixel goes to the right place: 3 wide, 2 high
    const Bytes in{1, 2, 3, 4, 5, 6};
    CHECK(turn(in, 3, 3, 2, 1, Rotation::Right90) == (Bytes{4, 1, 5, 2, 6, 3}));
    CHECK(turn(in, 3, 3, 2, 1, Rotation::Left90) == (Bytes{3, 6, 2, 5, 1, 4}));
    CHECK(turn(in, 3, 3, 2, 1, Rotation::None) == in);
    CHECK(rotatedWidth(3, 2, Rotation::Right90) == 2 && rotatedHeight(3, 2, Rotation::Right90) == 3);
    CHECK(rotatedWidth(3, 2, Rotation::None) == 3 && rotatedHeight(3, 2, Rotation::None) == 2);
  }
  {  // four quarter turns bring it back; right then left too; odd sizes, wide units, strides, extreme shapes
    struct Shape { int w, h; };
    for (Shape s : {Shape{3, 2}, Shape{5, 7}, Shape{1, 1}, Shape{1, 1000}, Shape{1000, 1}, Shape{1080, 1920}, Shape{9, 16}}) {
      for (int unit : {1, 2, 4}) {
        const int stride = s.w * unit + 3;  // rows carry padding
        const Bytes in = pattern(s.w, s.h, unit, stride, 0xEE);
        for (Rotation r : {Rotation::Right90, Rotation::Left90}) {
          int w = s.w, h = s.h;
          Bytes cur = in;
          int curStride = stride;
          for (int i = 0; i < 4; ++i) {
            int nw = 0, nh = 0;
            cur = turn(cur, curStride, w, h, unit, r, &nw, &nh);
            w = nw; h = nh; curStride = w * unit;
          }
          CHECK(w == s.w && h == s.h);
          bool same = true;  // compare without the padding
          for (int y = 0; y < s.h && same; ++y) {
            for (int x = 0; x < s.w * unit; ++x) {
              if (cur[static_cast<std::size_t>(y * s.w * unit + x)] != in[static_cast<std::size_t>(y * stride + x)]) { same = false; break; }
            }
          }
          CHECK(same);
        }
        int w1 = 0, h1 = 0;
        const Bytes right = turn(in, stride, s.w, s.h, unit, Rotation::Right90, &w1, &h1);
        const Bytes back = turn(right, w1 * unit, w1, h1, unit, Rotation::Left90);
        bool same = true;
        for (int y = 0; y < s.h && same; ++y) {
          for (int x = 0; x < s.w * unit; ++x) {
            if (back[static_cast<std::size_t>(y * s.w * unit + x)] != in[static_cast<std::size_t>(y * stride + x)]) { same = false; break; }
          }
        }
        CHECK(same);
      }
    }
  }
  {  // padding of the destination rows is left alone
    const Bytes in{1, 2, 3, 4, 5, 6};
    Bytes outTall(3 * 5, 0x77);
    CHECK(rotatePlane(in.data(), 3, 3, 2, 1, Rotation::Right90, outTall.data(), 5));
    CHECK(outTall[0] == 4 && outTall[1] == 1 && outTall[2] == 0x77 && outTall[5] == 5 && outTall[6] == 2 && outTall[7] == 0x77);
  }
  {  // nonsense is refused and nothing is written
    const Bytes in(64, 1);
    Bytes out(64, 7);
    const Bytes untouched(64, 7);
    CHECK(!rotatePlane(nullptr, 4, 4, 2, 1, Rotation::Right90, out.data(), 2));
    CHECK(!rotatePlane(in.data(), 4, 4, 2, 1, Rotation::Right90, nullptr, 2));
    CHECK(!rotatePlane(in.data(), 3, 4, 2, 1, Rotation::Right90, out.data(), 2));  // source rows too short
    CHECK(!rotatePlane(in.data(), 4, 4, 2, 1, Rotation::Right90, out.data(), 1));  // result rows too short
    CHECK(!rotatePlane(in.data(), 4, 0, 2, 1, Rotation::Right90, out.data(), 2));
    CHECK(!rotatePlane(in.data(), 4, 4, 2, 0, Rotation::Right90, out.data(), 2));
    CHECK(!rotatePlane(in.data(), 4, 4, 100000, 1, Rotation::Right90, out.data(), 100000));
    CHECK(out == untouched);
  }

  // ---- NV12 ----
  {  // even size: the colour plane equals "turn the full-size colour picture, then take every second sample"
    const int w = 6, h = 4;
    const int cw = w / 2, ch = h / 2;
    Bytes y = pattern(w, h, 1, w, 0);
    Bytes uv = pattern(cw, ch, 2, cw * 2, 0);
    for (Rotation r : {Rotation::Right90, Rotation::Left90, Rotation::None}) {
      const int ow = rotatedWidth(w, h, r), oh = rotatedHeight(w, h, r);
      Bytes yOut(static_cast<std::size_t>(ow * oh)), uvOut(static_cast<std::size_t>(ow * oh / 2));
      CHECK(rotateNv12(y.data(), w, uv.data(), cw * 2, w, h, r, yOut.data(), ow, uvOut.data(), ow));
      // Reference: colour pair at every luma pixel, turned like the brightness, sampled at even places.
      Bytes full(static_cast<std::size_t>(w * h * 2));
      for (int py = 0; py < h; ++py) {
        for (int px = 0; px < w; ++px) {
          full[static_cast<std::size_t>((py * w + px) * 2)] = uv[static_cast<std::size_t>((py / 2 * cw + px / 2) * 2)];
          full[static_cast<std::size_t>((py * w + px) * 2 + 1)] = uv[static_cast<std::size_t>((py / 2 * cw + px / 2) * 2 + 1)];
        }
      }
      const Bytes fullTurned = turn(full, w * 2, w, h, 2, r);
      Bytes want(uvOut.size());
      for (int cy = 0; cy < oh / 2; ++cy) {
        for (int cx = 0; cx < ow / 2; ++cx) {
          for (int k = 0; k < 2; ++k) {
            want[static_cast<std::size_t>((cy * (ow / 2) + cx) * 2 + k)] =
                fullTurned[static_cast<std::size_t>((cy * 2 * ow + cx * 2) * 2 + k)];
          }
        }
      }
      CHECK(uvOut == want);
      CHECK(yOut == turn(y, w, w, h, 1, r));
      // A colour pair is never split: Cb stays at even places, Cr at odd places.
      for (std::size_t i = 0; i < uvOut.size(); i += 2) {
        bool found = false;
        for (std::size_t j = 0; j < uv.size(); j += 2) found = found || (uv[j] == uvOut[i] && uv[j + 1] == uvOut[i + 1]);
        CHECK(found);
      }
    }
  }
  {  // odd size 5 x 3: sizes follow the rounded-up colour plane and the corner samples come from the right corners
    const int w = 5, h = 3;  // colour plane 3 x 2
    Bytes y = pattern(w, h, 1, w, 0);
    Bytes uv{10, 110, 11, 111, 12, 112,  //
             13, 113, 14, 114, 15, 115};
    {
      const int ow = 3, oh = 5;  // colour plane 2 x 3
      Bytes yOut(static_cast<std::size_t>(ow * oh)), uvOut(static_cast<std::size_t>(2 * 2 * 3));
      CHECK(rotateNv12(y.data(), w, uv.data(), 6, w, h, Rotation::Right90, yOut.data(), ow, uvOut.data(), 4));
      // turned right, the colour plane [10 11 12 / 13 14 15] becomes [13 10 / 14 11 / 15 12]
      CHECK(uvOut == (Bytes{13, 113, 10, 110, 14, 114, 11, 111, 15, 115, 12, 112}));
      CHECK(yOut == turn(y, w, w, h, 1, Rotation::Right90));
    }
    {
      Bytes yOut(15), uvOut(12);
      CHECK(rotateNv12(y.data(), w, uv.data(), 6, w, h, Rotation::Left90, yOut.data(), 3, uvOut.data(), 4));
      CHECK(uvOut == (Bytes{12, 112, 15, 115, 11, 111, 14, 114, 10, 110, 13, 113}));
    }
    {  // four turns bring the odd picture back
      Bytes ay = y, auv = uv;
      int cw = w, ch = h;
      for (int i = 0; i < 4; ++i) {
        const int ow = ch, oh = cw;
        Bytes ny(static_cast<std::size_t>(ow * oh)), nuv(static_cast<std::size_t>(2 * ((ow + 1) / 2) * ((oh + 1) / 2)));
        CHECK(rotateNv12(ay.data(), cw, auv.data(), 2 * ((cw + 1) / 2), cw, ch, Rotation::Right90, ny.data(), ow, nuv.data(),
                         2 * ((ow + 1) / 2)));
        ay = ny; auv = nuv; cw = ow; ch = oh;
      }
      CHECK(cw == w && ch == h && ay == y && auv == uv);
    }
  }
  {  // nonsense is refused and nothing is written
    Bytes in(64, 1), a(64, 7), b(64, 7);
    CHECK(!rotateNv12(in.data(), 4, in.data(), 3, 4, 2, Rotation::Right90, a.data(), 2, b.data(), 2));  // colour rows too short
    CHECK(!rotateNv12(in.data(), 4, in.data(), 4, 4, 2, Rotation::Right90, a.data(), 1, b.data(), 2));
    CHECK(!rotateNv12(in.data(), 4, in.data(), 4, 4, 2, Rotation::Right90, a.data(), 2, nullptr, 2));
    CHECK(!rotateNv12(in.data(), 4, in.data(), 4, 0, 2, Rotation::Right90, a.data(), 2, b.data(), 2));
    CHECK(a == Bytes(64, 7) && b == Bytes(64, 7));
  }

  // ---- fitting a turned picture ----
  {  // the standard (no turn) gives exactly what it gave before
    for (FitMode m : {FitMode::Letterbox, FitMode::CropToFill}) {
      const FitResult a = fit(360, 640, 1920, 1080, m);
      const FitResult b = fit(360, 640, 1920, 1080, m, Rotation::None);
      CHECK(a.src.x == b.src.x && a.src.y == b.src.y && a.src.w == b.src.w && a.src.h == b.src.h);
      CHECK(a.dst.x == b.dst.x && a.dst.y == b.dst.y && a.dst.w == b.dst.w && a.dst.h == b.dst.h);
    }
  }
  {  // a portrait phone picture turned a quarter turn fills a 16:9 output exactly
    for (Rotation r : {Rotation::Right90, Rotation::Left90}) {
      const FitResult f = fit(1080, 1920, 1920, 1080, FitMode::Letterbox, r);
      CHECK_NEAR(f.src.w, 1920, eps); CHECK_NEAR(f.src.h, 1080, eps);
      CHECK_NEAR(f.dst.x, 0, eps); CHECK_NEAR(f.dst.y, 0, eps);
      CHECK_NEAR(f.dst.w, 1920, eps); CHECK_NEAR(f.dst.h, 1080, eps);
    }
  }
  {  // a very tall picture turned: the turned picture is very wide, bars above and below
    const FitResult f = fit(100, 4000, 1920, 1080, FitMode::Letterbox, Rotation::Right90);
    CHECK_NEAR(f.src.w, 4000, eps); CHECK_NEAR(f.src.h, 100, eps);
    CHECK_NEAR(f.dst.w, 1920, eps); CHECK_NEAR(f.dst.h, 48, eps); CHECK_NEAR(f.dst.y, 516, eps);
  }
  {  // not turned, the same tall picture is a thin strip with bars left and right
    const FitResult f = fit(100, 4000, 1920, 1080, FitMode::Letterbox);
    CHECK_NEAR(f.dst.h, 1080, eps); CHECK_NEAR(f.dst.w, 27, eps);
  }
  {  // nonsense sizes still give empty rectangles when turned
    const FitResult f = fit(0, 720, 1920, 1080, FitMode::Letterbox, Rotation::Left90);
    CHECK_NEAR(f.dst.w, 0, eps); CHECK_NEAR(f.src.w, 0, eps);
  }
}
