#include "core/wav_writer.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <system_error>
#include <filesystem>
#include <string>
#include <utility>

namespace backhaul {
namespace {

class StdioFile final : public WavFile {
 public:
  explicit StdioFile(std::FILE* file) : file_(file) {}
  ~StdioFile() override {
    if (file_ != nullptr) std::fclose(file_);
  }
  bool write(const void* data, std::size_t bytes) override {
    if (file_ == nullptr) return fail(EBADF);
    if (std::fwrite(data, 1, bytes, file_) != bytes) return fail(errno);
    return true;
  }
  bool seek(std::uint64_t position) override {
    if (file_ == nullptr) return fail(EBADF);
#ifdef _WIN32
    if (_fseeki64(file_, static_cast<long long>(position), SEEK_SET) != 0) return fail(errno);
#else
    if (fseeko(file_, static_cast<off_t>(position), SEEK_SET) != 0) return fail(errno);
#endif
    return true;
  }
  bool flush() override {
    if (file_ == nullptr) return fail(EBADF);
    if (std::fflush(file_) != 0) return fail(errno);
    return true;
  }
  bool close() override {
    if (file_ == nullptr) return true;
    std::FILE* const file = file_;
    file_ = nullptr;
    if (std::fclose(file) != 0) return fail(errno);
    return true;
  }
  IoError error() const override { return error_; }

 private:
  bool fail(int code) {
    error_.diskFull = code == ENOSPC
#ifdef EDQUOT
                      || code == EDQUOT
#endif
        ;
    error_.text = code == 0 ? std::string("unknown error") : std::generic_category().message(code);
    return false;
  }
  std::FILE* file_;
  IoError error_;
};

void put16(unsigned char* p, std::uint32_t v) {
  p[0] = static_cast<unsigned char>(v & 0xFF);
  p[1] = static_cast<unsigned char>((v >> 8) & 0xFF);
}
void put32(unsigned char* p, std::uint32_t v) {
  put16(p, v & 0xFFFF);
  put16(p + 2, v >> 16);
}

}  // namespace

std::unique_ptr<WavFile> createWavFile(const std::string& pathUtf8, IoError* error) {
  std::FILE* file = nullptr;
  // The name is UTF-8; the file functions of Windows need it as UTF-16.
  const std::filesystem::path path{std::u8string(pathUtf8.begin(), pathUtf8.end())};
#ifdef _WIN32
  const errno_t opened = _wfopen_s(&file, path.c_str(), L"wbx");
  if (opened != 0) {
    file = nullptr;
    errno = opened;
  }
#else
  file = std::fopen(path.c_str(), "wbx");
#endif
  if (file == nullptr) {
    const int code = errno;
    if (error != nullptr) {
      error->diskFull = code == ENOSPC;
      error->text = code == EEXIST ? std::string("the file already exists") : std::generic_category().message(code);
    }
    return nullptr;
  }
  return std::make_unique<StdioFile>(file);
}

WavWriter::WavWriter(int sampleRate, int channels, std::uint64_t maxDataBytes)
    : rate_(sampleRate), channels_(channels), maxData_(maxDataBytes < kMaxDataBytes ? maxDataBytes : kMaxDataBytes) {
  const std::uint64_t block = static_cast<std::uint64_t>(channels_ > 0 ? channels_ : 1) * 2;
  maxData_ -= maxData_ % block;
}

WavWriter::~WavWriter() {
  if (file_ != nullptr) close();  // nobody can be told about a failure here; close() is the way to learn it
}

bool WavWriter::fail(const IoError& error) {
  failed_ = true;
  error_ = error;
  return false;
}

bool WavWriter::writeHeader(bool report) {
  const std::uint64_t data = frames_ * static_cast<std::uint64_t>(channels_) * 2;
  const std::uint32_t block = static_cast<std::uint32_t>(channels_) * 2;
  unsigned char h[kHeaderBytes];
  std::memcpy(h, "RIFF", 4);
  put32(h + 4, static_cast<std::uint32_t>(36 + data));
  std::memcpy(h + 8, "WAVEfmt ", 8);
  put32(h + 16, 16);
  put16(h + 20, 1);  // PCM
  put16(h + 22, static_cast<std::uint32_t>(channels_));
  put32(h + 24, static_cast<std::uint32_t>(rate_));
  put32(h + 28, static_cast<std::uint32_t>(rate_) * block);
  put16(h + 32, block);
  put16(h + 34, 16);
  std::memcpy(h + 36, "data", 4);
  put32(h + 40, static_cast<std::uint32_t>(data));
  if (file_->write(h, sizeof(h))) return true;
  return report ? fail(file_->error()) : false;
}

bool WavWriter::open(std::unique_ptr<WavFile> file) {
  if (file == nullptr || file_ != nullptr || rate_ <= 0 || channels_ < 1 || channels_ > 8) return false;
  file_ = std::move(file);
  frames_ = 0;
  failed_ = false;
  error_ = {};
  if (!writeHeader() || !file_->flush()) {
    if (!failed_) fail(file_->error());
    return false;
  }
  return true;
}

std::uint64_t WavWriter::room() const {
  const std::uint64_t block = static_cast<std::uint64_t>(channels_) * 2;
  const std::uint64_t used = frames_ * block;
  return used >= maxData_ ? 0 : (maxData_ - used) / block;
}

bool WavWriter::write(const std::int16_t* samples, std::size_t frames) {
  if (file_ == nullptr || failed_ || samples == nullptr || frames > room()) return false;
  if (frames == 0) return true;
  // Samples are little-endian in the file whatever this machine is.
  const std::size_t count = frames * static_cast<std::size_t>(channels_);
  unsigned char block[4096];
  std::size_t done = 0;
  while (done < count) {
    const std::size_t n = std::min<std::size_t>(count - done, sizeof(block) / 2);
    for (std::size_t i = 0; i < n; ++i) put16(block + i * 2, static_cast<std::uint16_t>(samples[done + i]));
    if (!file_->write(block, n * 2)) return fail(file_->error());
    done += n;
  }
  frames_ += frames;
  return true;
}

bool WavWriter::updateHeader() {
  if (file_ == nullptr || failed_) return false;
  const std::uint64_t end = kHeaderBytes + frames_ * static_cast<std::uint64_t>(channels_) * 2;
  if (!file_->flush() || !file_->seek(0) || !writeHeader() || !file_->flush() || !file_->seek(end)) {
    if (!failed_) fail(file_->error());
    return false;
  }
  return true;
}

bool WavWriter::close() {
  if (file_ == nullptr) return !failed_;
  if (failed_) {
    // What was written before the failure should still open as a WAV file. The header's
    // place on disk is already allocated, so this can work even on a full disk; if it does
    // not, the first error stays the one that is reported.
    if (file_->seek(0)) writeHeader(false);
    file_->flush();
    file_->close();
    file_.reset();
    return false;
  }
  bool ok = updateHeader();
  const bool closed = file_->close();
  if (ok && !closed) {
    fail(file_->error());
    ok = false;
  }
  file_.reset();
  return ok;
}

}  // namespace backhaul
