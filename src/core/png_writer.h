// Writes a picture as a PNG file, with no outside library. The picture goes in as stored
// (uncompressed) deflate blocks: the files are large, but every viewer opens them and the
// code stays small enough to check by eye. Used for the "save a snapshot" button of a slot.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/wav_writer.h"  // IoError

namespace backhaul {

// CRC-32 (the one PNG uses) and Adler-32 (the one zlib uses). `seed` continues an earlier
// run: crc32(b, nb, crc32(a, na)) is the CRC of a followed by b. Adler's start value is 1.
std::uint32_t crc32(const std::uint8_t* data, std::size_t size, std::uint32_t seed = 0);
std::uint32_t adler32(const std::uint8_t* data, std::size_t size, std::uint32_t seed = 1);

// The largest picture accepted, per side. Bigger sizes, empty pictures, a null pointer and
// a stride shorter than one row all return false and write nothing.
constexpr int kMaxPngSide = 16384;

// `bgra` is 32-bit pixels in B, G, R, A byte order (what i420ToBgra writes and what Qt's
// RGB32 holds on a little-endian PC); rows are `strideBytes` apart. Alpha is dropped: the
// PNG is plain 8-bit RGB. `out` is replaced by the whole file.
bool encodePngFromBgra(const std::uint8_t* bgra, int width, int height, std::size_t strideBytes,
                       std::vector<std::uint8_t>* out);

// Encodes and writes to a NEW file; never replaces one that exists. `pathUtf8` may be any
// Unicode name. On failure nothing is left behind and `error` says why (if given).
bool savePngFromBgra(const std::string& pathUtf8, const std::uint8_t* bgra, int width, int height,
                     std::size_t strideBytes, IoError* error);

// "20261130-153000_2.png"; attempt 1 is that, 2 adds "-2" before the dot, and so on.
// The slot number is cut down to letters and digits (no person's name goes in a file name).
std::string snapshotFileName(const std::string& stamp, const std::string& slotNumber, int attempt);

}  // namespace backhaul
