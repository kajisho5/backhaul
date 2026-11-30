#include "core/png_writer.h"

#include <array>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <system_error>

namespace backhaul {
namespace {

constexpr std::size_t kMaxStoredBlock = 65535;
constexpr std::uint64_t kMaxRawBytes = 1ull << 30;  // keeps the one IDAT chunk under the PNG limit of 2^31 - 1

const std::array<std::uint32_t, 256>& crcTable() {
  static const std::array<std::uint32_t, 256> table = [] {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t n = 0; n < 256; ++n) {
      std::uint32_t c = n;
      for (int k = 0; k < 8; ++k) c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      t[n] = c;
    }
    return t;
  }();
  return table;
}

void put32be(std::vector<std::uint8_t>* v, std::uint32_t x) {
  v->push_back(static_cast<std::uint8_t>(x >> 24));
  v->push_back(static_cast<std::uint8_t>((x >> 16) & 0xFF));
  v->push_back(static_cast<std::uint8_t>((x >> 8) & 0xFF));
  v->push_back(static_cast<std::uint8_t>(x & 0xFF));
}

// Length, type, data, CRC over type + data. `data` is the chunk body already placed in `body`.
void putChunk(std::vector<std::uint8_t>* out, const char type[4], const std::vector<std::uint8_t>& body) {
  put32be(out, static_cast<std::uint32_t>(body.size()));
  const std::size_t start = out->size();
  out->insert(out->end(), type, type + 4);
  out->insert(out->end(), body.begin(), body.end());
  put32be(out, crc32(out->data() + start, out->size() - start));
}

}  // namespace

std::uint32_t crc32(const std::uint8_t* data, std::size_t size, std::uint32_t seed) {
  const auto& table = crcTable();
  std::uint32_t c = seed ^ 0xFFFFFFFFu;
  for (std::size_t i = 0; i < size; ++i) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

std::uint32_t adler32(const std::uint8_t* data, std::size_t size, std::uint32_t seed) {
  constexpr std::uint32_t kMod = 65521;
  std::uint32_t a = seed & 0xFFFF;
  std::uint32_t b = seed >> 16;
  std::size_t i = 0;
  while (i < size) {
    const std::size_t end = i + (size - i < 5552 ? size - i : 5552);  // the most that cannot overflow 32 bits
    for (; i < end; ++i) {
      a += data[i];
      b += a;
    }
    a %= kMod;
    b %= kMod;
  }
  return (b << 16) | a;
}

bool encodePngFromBgra(const std::uint8_t* bgra, int width, int height, std::size_t strideBytes,
                       std::vector<std::uint8_t>* out) {
  if (out == nullptr || bgra == nullptr || width <= 0 || height <= 0 || width > kMaxPngSide || height > kMaxPngSide) {
    return false;
  }
  const std::size_t w = static_cast<std::size_t>(width);
  const std::size_t h = static_cast<std::size_t>(height);
  if (strideBytes < w * 4) return false;
  const std::size_t rowBytes = 1 + w * 3;  // filter byte "none" + R, G, B
  const std::uint64_t rawBytes = static_cast<std::uint64_t>(rowBytes) * h;
  if (rawBytes > kMaxRawBytes) return false;

  std::vector<std::uint8_t> raw(static_cast<std::size_t>(rawBytes));
  std::uint8_t* dst = raw.data();
  for (std::size_t y = 0; y < h; ++y) {
    const std::uint8_t* src = bgra + y * strideBytes;
    *dst++ = 0;
    for (std::size_t x = 0; x < w; ++x, src += 4) {
      *dst++ = src[2];
      *dst++ = src[1];
      *dst++ = src[0];
    }
  }

  // zlib stream: header, stored blocks of at most 65535 bytes, Adler-32 of the raw data.
  std::vector<std::uint8_t> idat;
  idat.reserve(raw.size() + raw.size() / kMaxStoredBlock * 5 + 16);
  idat.push_back(0x78);
  idat.push_back(0x01);
  for (std::size_t pos = 0; pos < raw.size();) {
    const std::size_t n = raw.size() - pos < kMaxStoredBlock ? raw.size() - pos : kMaxStoredBlock;
    const bool last = pos + n == raw.size();
    idat.push_back(last ? 1 : 0);
    idat.push_back(static_cast<std::uint8_t>(n & 0xFF));
    idat.push_back(static_cast<std::uint8_t>(n >> 8));
    idat.push_back(static_cast<std::uint8_t>(~n & 0xFF));
    idat.push_back(static_cast<std::uint8_t>((~n >> 8) & 0xFF));
    idat.insert(idat.end(), raw.begin() + static_cast<std::ptrdiff_t>(pos), raw.begin() + static_cast<std::ptrdiff_t>(pos + n));
    pos += n;
  }
  put32be(&idat, adler32(raw.data(), raw.size()));

  std::vector<std::uint8_t> file;
  file.reserve(idat.size() + 64);
  static const std::uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  file.insert(file.end(), kSignature, kSignature + 8);
  std::vector<std::uint8_t> ihdr;
  put32be(&ihdr, static_cast<std::uint32_t>(width));
  put32be(&ihdr, static_cast<std::uint32_t>(height));
  ihdr.push_back(8);  // bit depth
  ihdr.push_back(2);  // colour type: RGB
  ihdr.push_back(0);  // deflate
  ihdr.push_back(0);  // filter method 0
  ihdr.push_back(0);  // not interlaced
  putChunk(&file, "IHDR", ihdr);
  putChunk(&file, "IDAT", idat);
  putChunk(&file, "IEND", {});
  *out = std::move(file);
  return true;
}

bool savePngFromBgra(const std::string& pathUtf8, const std::uint8_t* bgra, int width, int height,
                     std::size_t strideBytes, IoError* error) {
  std::vector<std::uint8_t> bytes;
  if (!encodePngFromBgra(bgra, width, height, strideBytes, &bytes)) {
    if (error != nullptr) {
      error->diskFull = false;
      error->text = "there is no picture to save";
    }
    return false;
  }
  IoError local;
  IoError* const why = error != nullptr ? error : &local;
  auto file = createWavFile(pathUtf8, why);  // a plain "new file, never replace" writer; the name is from the WAV side
  if (file == nullptr) return false;
  const bool wrote = file->write(bytes.data(), bytes.size());
  if (!wrote) *why = file->error();
  const bool closed = file->close();
  if (wrote && !closed) *why = file->error();
  if (wrote && closed) return true;
  // Half a picture is worse than none: take the broken file away. (The reason stays as reported.)
  std::error_code ignored;
  std::filesystem::remove(std::filesystem::path{std::u8string(pathUtf8.begin(), pathUtf8.end())}, ignored);
  return false;
}

std::string snapshotFileName(const std::string& stamp, const std::string& slotNumber, int attempt) {
  std::string number;
  for (const char c : slotNumber) {
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) number.push_back(c);
  }
  if (number.empty()) number = "x";
  std::string name = stamp + "_" + number;
  if (attempt > 1) name += "-" + std::to_string(attempt);
  return name + ".png";
}

}  // namespace backhaul
