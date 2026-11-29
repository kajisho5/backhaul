// A WAV "file" in memory for tests, with the failures a disk can have.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "core/wav_writer.h"

struct FakeDisk {
  std::vector<unsigned char> bytes;
  std::uint64_t total = 0;          // bytes ever written past the end (also those not kept)
  std::size_t keepOnly = 0;         // when set: only this many bytes from the start are kept
  std::uint64_t capacity = ~0ull;   // the file cannot grow beyond this many bytes (a full disk)
  bool failWrites = false;
  bool failSeek = false;
  bool failFlush = false;
  bool closed = false;
};

class FakeFile final : public backhaul::WavFile {
 public:
  explicit FakeFile(std::shared_ptr<FakeDisk> disk) : d_(std::move(disk)) {}
  bool write(const void* data, std::size_t n) override {
    if (d_->failWrites) return fail(false, "write failed");
    const auto* p = static_cast<const unsigned char*>(data);
    if (d_->keepOnly != 0 && pos_ >= d_->keepOnly && d_->capacity == ~0ull) {  // counted, not kept: no need to go byte by byte
      pos_ += n;
      if (pos_ > d_->total) d_->total = pos_;
      return true;
    }
    for (std::size_t i = 0; i < n; ++i) {
      if (pos_ >= d_->capacity && pos_ >= d_->total) return fail(true, "no space left on device");
      if (d_->keepOnly != 0) {
        if (pos_ < d_->keepOnly) put(p[i]);
        else if (pos_ >= d_->total) d_->total = pos_ + 1;
      } else {
        put(p[i]);
      }
      ++pos_;
    }
    return true;
  }
  bool seek(std::uint64_t position) override {
    if (d_->failSeek) return fail(false, "seek failed");
    pos_ = position;
    return true;
  }
  bool flush() override { return d_->failFlush ? fail(false, "flush failed") : true; }
  bool close() override {
    d_->closed = true;
    return true;
  }
  backhaul::IoError error() const override { return error_; }

 private:
  void put(unsigned char v) {
    if (pos_ >= d_->bytes.size()) d_->bytes.resize(pos_ + 1);
    d_->bytes[pos_] = v;
    if (pos_ + 1 > d_->total) d_->total = pos_ + 1;
  }
  bool fail(bool full, const char* text) {
    error_.diskFull = full;
    error_.text = text;
    return false;
  }
  std::shared_ptr<FakeDisk> d_;
  std::uint64_t pos_ = 0;
  backhaul::IoError error_;
};
