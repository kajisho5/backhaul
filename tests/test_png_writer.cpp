#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

#include "check.h"
#include "core/png_writer.h"

namespace {

using Bytes = std::vector<std::uint8_t>;

std::uint32_t be32(const Bytes& b, std::size_t at) {
  return (static_cast<std::uint32_t>(b[at]) << 24) | (static_cast<std::uint32_t>(b[at + 1]) << 16) |
         (static_cast<std::uint32_t>(b[at + 2]) << 8) | static_cast<std::uint32_t>(b[at + 3]);
}

struct Decoded {
  bool ok = false;
  int width = 0;
  int height = 0;
  Bytes rgb;  // width * height * 3
};

// A small reader of our own, written from the PNG and zlib rules and not from the writer:
// checks the signature, every chunk's CRC, the zlib header, the stored blocks and Adler-32.
Decoded readPng(const Bytes& file) {
  Decoded d;
  static const std::uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (file.size() < 8 || std::memcmp(file.data(), sig, 8) != 0) return d;
  std::size_t pos = 8;
  Bytes idat;
  bool sawHeader = false;
  bool sawEnd = false;
  while (pos + 12 <= file.size()) {
    const std::uint32_t length = be32(file, pos);
    if (pos + 12 + length > file.size()) return d;
    const std::uint32_t crcInFile = be32(file, pos + 8 + length);
    if (backhaul::crc32(file.data() + pos + 4, 4 + length) != crcInFile) return d;
    const std::string type(reinterpret_cast<const char*>(file.data() + pos + 4), 4);
    const std::uint8_t* body = file.data() + pos + 8;
    if (type == "IHDR") {
      if (length != 13 || body[8] != 8 || body[9] != 2 || body[10] != 0 || body[11] != 0 || body[12] != 0) return d;
      d.width = static_cast<int>(be32(file, pos + 8));
      d.height = static_cast<int>(be32(file, pos + 12));
      sawHeader = true;
    } else if (type == "IDAT") {
      idat.insert(idat.end(), body, body + length);
    } else if (type == "IEND") {
      sawEnd = length == 0;
    }
    pos += 12 + length;
  }
  if (!sawHeader || !sawEnd || pos != file.size() || idat.size() < 6) return d;
  if (((idat[0] << 8) | idat[1]) % 31 != 0 || (idat[0] & 0x0F) != 8) return d;
  Bytes raw;
  std::size_t at = 2;
  bool last = false;
  while (!last) {
    if (at + 5 > idat.size()) return d;
    last = (idat[at] & 1) != 0;
    if ((idat[at] & 6) != 0) return d;  // only stored blocks
    const std::size_t n = static_cast<std::size_t>(idat[at + 1]) | (static_cast<std::size_t>(idat[at + 2]) << 8);
    const std::size_t inv = static_cast<std::size_t>(idat[at + 3]) | (static_cast<std::size_t>(idat[at + 4]) << 8);
    if ((n ^ 0xFFFF) != inv || at + 5 + n > idat.size()) return d;
    raw.insert(raw.end(), idat.begin() + static_cast<std::ptrdiff_t>(at + 5), idat.begin() + static_cast<std::ptrdiff_t>(at + 5 + n));
    at += 5 + n;
  }
  if (at + 4 != idat.size() || be32(idat, at) != backhaul::adler32(raw.data(), raw.size())) return d;
  const std::size_t w = static_cast<std::size_t>(d.width);
  const std::size_t h = static_cast<std::size_t>(d.height);
  if (raw.size() != h * (1 + w * 3)) return d;
  for (std::size_t y = 0; y < h; ++y) {
    if (raw[y * (1 + w * 3)] != 0) return d;  // only "no filter"
    d.rgb.insert(d.rgb.end(), raw.begin() + static_cast<std::ptrdiff_t>(y * (1 + w * 3) + 1),
                 raw.begin() + static_cast<std::ptrdiff_t>((y + 1) * (1 + w * 3)));
  }
  d.ok = true;
  return d;
}

// A picture with a different value in every pixel; `stride` pixels' worth of bytes per row
// (extra bytes are filled with 0xEE so a reader that strays into them is caught).
Bytes makePicture(int width, int height, std::size_t stride) {
  Bytes b(stride * static_cast<std::size_t>(height), 0xEE);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      std::uint8_t* p = b.data() + stride * static_cast<std::size_t>(y) + static_cast<std::size_t>(x) * 4;
      p[0] = static_cast<std::uint8_t>(x * 7 + y * 3);        // B
      p[1] = static_cast<std::uint8_t>(x * 5 + y * 11 + 1);   // G
      p[2] = static_cast<std::uint8_t>(x * 13 + y * 2 + 2);   // R
      p[3] = 0xFF;
    }
  }
  return b;
}

bool roundTrips(int width, int height, std::size_t extraStride) {
  const std::size_t stride = static_cast<std::size_t>(width) * 4 + extraStride;
  const Bytes pic = makePicture(width, height, stride);
  Bytes png;
  if (!backhaul::encodePngFromBgra(pic.data(), width, height, stride, &png)) return false;
  const Decoded d = readPng(png);
  if (!d.ok || d.width != width || d.height != height) return false;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::uint8_t* p = pic.data() + stride * static_cast<std::size_t>(y) + static_cast<std::size_t>(x) * 4;
      const std::uint8_t* q = d.rgb.data() + (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 3;
      if (q[0] != p[2] || q[1] != p[1] || q[2] != p[0]) return false;  // R, G, B from B, G, R
    }
  }
  return true;
}

}  // namespace

void testPngWriter() {
  {  // the two checksums against the published test value for "123456789"
    const std::uint8_t text[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(backhaul::crc32(text, 9) == 0xCBF43926u);
    CHECK(backhaul::adler32(text, 9) == 0x091E01DEu);
    CHECK(backhaul::crc32(nullptr, 0) == 0u);
    CHECK(backhaul::adler32(nullptr, 0) == 1u);
    // Continuing a run gives the same answer as one run
    CHECK(backhaul::crc32(text + 4, 5, backhaul::crc32(text, 4)) == 0xCBF43926u);
    CHECK(backhaul::adler32(text + 4, 5, backhaul::adler32(text, 4)) == 0x091E01DEu);
    // A long run of 0xFF bytes would overflow a careless sum
    const Bytes ff(200000, 0xFF);
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (const std::uint8_t v : ff) {
      a = (a + v) % 65521;
      b = (b + a) % 65521;
    }
    CHECK(backhaul::adler32(ff.data(), ff.size()) == ((b << 16) | a));
  }
  {  // the pixels come back as they went in, for sizes odd and even, with and without row padding
    CHECK(roundTrips(1, 1, 0));
    CHECK(roundTrips(3, 5, 0));
    CHECK(roundTrips(7, 1, 0));
    CHECK(roundTrips(1, 9, 0));
    CHECK(roundTrips(257, 3, 0));
    CHECK(roundTrips(64, 48, 0));
    CHECK(roundTrips(5, 4, 12));  // rows 12 bytes longer than the pixels
    CHECK(roundTrips(200, 121, 0));  // more than one stored block (72 600 bytes of rows)
  }
  {  // the file starts the way a PNG must, and its size follows from the rules
    const Bytes pic = makePicture(4, 2, 16);
    Bytes png;
    CHECK(backhaul::encodePngFromBgra(pic.data(), 4, 2, 16, &png));
    CHECK(png.size() >= 8 && png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G');
    // signature 8 + IHDR 25 + IDAT (12 + 2 + 5 + 2*13 + 4) + IEND 12
    CHECK(png.size() == 8 + 25 + (12 + 2 + 5 + 26 + 4) + 12);
  }
  {  // a damaged copy is refused by the reader (so the reader would notice a wrong CRC or Adler)
    const Bytes pic = makePicture(6, 6, 24);
    Bytes png;
    CHECK(backhaul::encodePngFromBgra(pic.data(), 6, 6, 24, &png));
    CHECK(readPng(png).ok);
    Bytes badPixel = png;
    badPixel[8 + 25 + 8 + 2 + 5 + 3] ^= 0x01;  // inside the picture data: CRC no longer fits
    CHECK(!readPng(badPixel).ok);
  }
  {  // nothing to save: an error, never a file
    Bytes png{1, 2, 3};
    const Bytes pic = makePicture(2, 2, 8);
    CHECK(!backhaul::encodePngFromBgra(nullptr, 2, 2, 8, &png));  // no frame
    CHECK(!backhaul::encodePngFromBgra(pic.data(), 0, 2, 8, &png));
    CHECK(!backhaul::encodePngFromBgra(pic.data(), 2, 0, 8, &png));
    CHECK(!backhaul::encodePngFromBgra(pic.data(), -2, 2, 8, &png));
    CHECK(!backhaul::encodePngFromBgra(pic.data(), 2, 2, 7, &png));  // a row shorter than its pixels
    CHECK(!backhaul::encodePngFromBgra(pic.data(), backhaul::kMaxPngSide + 1, 1, 1u << 20, &png));
    CHECK(!backhaul::encodePngFromBgra(pic.data(), 2, 2, 8, nullptr));
  }
  {  // real files: new, never replacing; an empty picture leaves nothing behind
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "backhaul-test-png-otter";
    std::error_code ignored;
    fs::remove_all(dir, ignored);
    fs::create_directories(dir);
    const std::string path = (dir / "snap-otter.png").string();
    const Bytes pic = makePicture(5, 3, 20);
    backhaul::IoError error;
    CHECK(backhaul::savePngFromBgra(path, pic.data(), 5, 3, 20, &error));
    std::ifstream in(path, std::ios::binary);
    const Bytes onDisk((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const Decoded d = readPng(onDisk);
    CHECK(d.ok && d.width == 5 && d.height == 3);
    CHECK(!backhaul::savePngFromBgra(path, pic.data(), 5, 3, 20, &error));  // not replaced
    CHECK(!error.text.empty());
    std::ifstream again(path, std::ios::binary);
    CHECK(Bytes((std::istreambuf_iterator<char>(again)), std::istreambuf_iterator<char>()) == onDisk);
    const std::string empty = (dir / "empty-otter.png").string();
    CHECK(!backhaul::savePngFromBgra(empty, nullptr, 0, 0, 0, &error));
    CHECK(!error.text.empty());
    CHECK(!fs::exists(empty));
    CHECK(!backhaul::savePngFromBgra((dir / "no-such-folder" / "x.png").string(), pic.data(), 5, 3, 20, &error));
    CHECK(!error.text.empty());
    fs::remove_all(dir, ignored);
  }
  {  // file names: slot number and time only
    CHECK(backhaul::snapshotFileName("20261130-153000", "2", 1) == "20261130-153000_2.png");
    CHECK(backhaul::snapshotFileName("20261130-153000", "S", 3) == "20261130-153000_S-3.png");
    CHECK(backhaul::snapshotFileName("20261130-153000", "../a b", 1) == "20261130-153000_ab.png");
    CHECK(backhaul::snapshotFileName("20261130-153000", "", 1) == "20261130-153000_x.png");
  }
}
