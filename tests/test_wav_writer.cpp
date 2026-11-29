#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "check.h"
#include "core/wav_writer.h"
#include "wav_test_file.h"

using backhaul::WavWriter;

namespace {

std::uint32_t u32(const std::vector<unsigned char>& b, std::size_t at) {
  return static_cast<std::uint32_t>(b[at]) | (static_cast<std::uint32_t>(b[at + 1]) << 8) | (static_cast<std::uint32_t>(b[at + 2]) << 16) |
         (static_cast<std::uint32_t>(b[at + 3]) << 24);
}
std::int16_t s16(const std::vector<unsigned char>& b, std::size_t at) {
  return static_cast<std::int16_t>(static_cast<std::uint16_t>(b[at] | (b[at + 1] << 8)));
}

}  // namespace

void testWavWriter() {
  {  // header and samples, as other programs expect them
    auto memory = std::make_shared<FakeDisk>();
    WavWriter w(48000, 1);
    CHECK(w.open(std::make_unique<FakeFile>(memory)));
    CHECK(memory->bytes.size() == 44);
    CHECK(u32(memory->bytes, 40) == 0);  // valid from the start: no sound yet
    const std::int16_t s[3] = {1, -2, 32767};
    CHECK(w.write(s, 3));
    CHECK(w.close());
    const auto& b = memory->bytes;
    CHECK(b.size() == 44 + 6);
    CHECK(std::memcmp(b.data(), "RIFF", 4) == 0 && std::memcmp(b.data() + 8, "WAVEfmt ", 8) == 0 && std::memcmp(b.data() + 36, "data", 4) == 0);
    CHECK(u32(b, 4) == 36 + 6 && u32(b, 16) == 16 && u32(b, 24) == 48000 && u32(b, 28) == 96000);
    CHECK(b[20] == 1 && b[22] == 1 && b[32] == 2 && b[34] == 16);  // PCM, mono, 2 bytes a frame, 16 bits
    CHECK(u32(b, 40) == 6);
    CHECK(s16(b, 44) == 1 && s16(b, 46) == -2 && s16(b, 48) == 32767);
    CHECK(memory->closed);
    CHECK(w.close());  // again: nothing happens
  }
  {  // stereo: the sizes count both channels
    auto memory = std::make_shared<FakeDisk>();
    WavWriter w(44100, 2);
    CHECK(w.open(std::make_unique<FakeFile>(memory)));
    const std::int16_t s[4] = {1, 2, 3, 4};
    CHECK(w.write(s, 2));
    CHECK(w.close());
    CHECK(u32(memory->bytes, 40) == 8 && u32(memory->bytes, 28) == 44100 * 4 && memory->bytes[32] == 4);
  }
  {  // the header is brought up to date while recording, and writing goes on after it
    auto memory = std::make_shared<FakeDisk>();
    WavWriter w(48000, 1);
    CHECK(w.open(std::make_unique<FakeFile>(memory)));
    const std::int16_t s[4] = {10, 20, 30, 40};
    CHECK(w.write(s, 4));
    CHECK(u32(memory->bytes, 40) == 0);  // not yet
    CHECK(w.updateHeader());
    CHECK(u32(memory->bytes, 40) == 8 && u32(memory->bytes, 4) == 44);  // a cut-off file would be fine now
    CHECK(w.write(s, 2));
    CHECK(w.close());
    CHECK(memory->bytes.size() == 44 + 12);
    CHECK(u32(memory->bytes, 40) == 12);
    CHECK(s16(memory->bytes, 44 + 8) == 10 && s16(memory->bytes, 44 + 10) == 20);  // after the update, not over the earlier sound
    CHECK(s16(memory->bytes, 44) == 10 && s16(memory->bytes, 44 + 6) == 40);
  }
  {  // the size limit: what does not fit is refused whole, nothing half-written
    auto memory = std::make_shared<FakeDisk>();
    WavWriter w(48000, 1, 10);  // 5 frames
    CHECK(w.open(std::make_unique<FakeFile>(memory)));
    CHECK(w.room() == 5);
    const std::int16_t s[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(!w.write(s, 6));
    CHECK(!w.failed() && w.frames() == 0 && memory->bytes.size() == 44);
    CHECK(w.write(s, 5));
    CHECK(w.room() == 0);
    CHECK(!w.write(s, 1));
    CHECK(w.close());
    CHECK(u32(memory->bytes, 40) == 10);
  }
  {  // twenty minutes of one slot: sizes are exact (the sound itself is not kept in memory)
    auto memory = std::make_shared<FakeDisk>();
    memory->keepOnly = 44;  // count the rest
    WavWriter w(48000, 1);
    CHECK(w.open(std::make_unique<FakeFile>(memory)));
    std::vector<std::int16_t> block(4800, 7);
    for (int i = 0; i < 12000; ++i) {
      if (!w.write(block.data(), block.size())) break;
      if (i % 1000 == 0) CHECK(w.updateHeader());
    }
    CHECK(w.frames() == 57600000ull);
    CHECK(w.close());
    CHECK(u32(memory->bytes, 40) == 115200000u && u32(memory->bytes, 4) == 115200036u);
    CHECK(memory->total == 44 + 115200000ull);
  }
  {  // the whole range of the 32-bit size field is usable, to a whole number of frames
    WavWriter w(48000, 1);
    CHECK(WavWriter::kMaxDataBytes + 36 == 0xFFFFFFFFull);
    CHECK(w.room() == (WavWriter::kMaxDataBytes / 2));
    WavWriter stereo(48000, 2);
    CHECK(stereo.room() == WavWriter::kMaxDataBytes / 4);
  }
  {  // a full disk: the error says so, later writes refuse, what was written stays readable
    auto memory = std::make_shared<FakeDisk>();
    memory->capacity = 44 + 20;
    WavWriter w(48000, 1);
    CHECK(w.open(std::make_unique<FakeFile>(memory)));
    std::vector<std::int16_t> s(100, 5);
    CHECK(w.write(s.data(), 4));  // 8 bytes fit
    CHECK(!w.write(s.data(), 50));
    CHECK(w.failed() && w.error().diskFull && !w.error().text.empty());
    CHECK(!w.write(s.data(), 1));  // nothing more is accepted
    CHECK(!w.updateHeader());
    CHECK(!w.close());  // the caller learns the recording did not end well
    CHECK(w.error().diskFull);
    CHECK(memory->closed);
    CHECK(u32(memory->bytes, 40) == 8);  // the header still describes what was written
    CHECK(u32(memory->bytes, 4) == 36 + 8);
  }
  {  // a failure that is not about space
    auto memory = std::make_shared<FakeDisk>();
    memory->failWrites = true;
    WavWriter w(48000, 1);
    CHECK(!w.open(std::make_unique<FakeFile>(memory)));
    CHECK(w.failed() && !w.error().diskFull && !w.error().text.empty());
  }
  {  // a header that cannot be refreshed is an error, not silence
    auto memory = std::make_shared<FakeDisk>();
    WavWriter w(48000, 1);
    CHECK(w.open(std::make_unique<FakeFile>(memory)));
    memory->failSeek = true;
    CHECK(!w.updateHeader());
    CHECK(w.failed());
  }
  {  // real files: made new, never replacing one that exists
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "backhaul-test-wav-otter";
    std::error_code ignored;
    fs::remove_all(dir, ignored);
    fs::create_directories(dir);
    const std::string path = (dir / "rec-otter.wav").string();
    backhaul::IoError error;
    auto file = backhaul::createWavFile(path, &error);
    CHECK(file != nullptr);
    if (file != nullptr) {
      WavWriter w(48000, 1);
      CHECK(w.open(std::move(file)));
      const std::int16_t s[2] = {300, -300};
      CHECK(w.write(s, 2));
      CHECK(w.close());
      std::ifstream in(path, std::ios::binary);
      const std::vector<unsigned char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
      CHECK(b.size() == 48 && u32(b, 40) == 4 && s16(b, 44) == 300 && s16(b, 46) == -300);
      CHECK(backhaul::createWavFile(path, &error) == nullptr);  // not replaced
      CHECK(!error.text.empty());
      std::ifstream again(path, std::ios::binary);
      CHECK(std::vector<unsigned char>((std::istreambuf_iterator<char>(again)), std::istreambuf_iterator<char>()).size() == 48);
    }
    backhaul::IoError missing;
    CHECK(backhaul::createWavFile((dir / "no-such-folder" / "x.wav").string(), &missing) == nullptr);
    CHECK(!missing.text.empty());
    fs::remove_all(dir, ignored);
  }
}
