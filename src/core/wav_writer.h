// Writes a 16-bit PCM WAV file. The header is valid from the first moment and is made
// right again from time to time, so a file that was cut short (power loss, crash) still
// opens and holds nearly everything. Every failure is reported to the caller with the
// reason; nothing is swallowed. Not meant for the audio thread: it writes to disk.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace backhaul {

struct IoError {
  bool diskFull = false;  // the disk (or the user's quota) has no room left
  std::string text;       // what the system said; may be empty
};

// Where the bytes go. The real one is a file; tests bring their own.
class WavFile {
 public:
  virtual ~WavFile() = default;
  virtual bool write(const void* data, std::size_t bytes) = 0;
  virtual bool seek(std::uint64_t position) = 0;
  virtual bool flush() = 0;
  virtual bool close() = 0;
  // The reason for the last call that returned false.
  virtual IoError error() const = 0;
};

// Creates a new file. Never replaces one that is already there. `pathUtf8` may be any
// Unicode name. Returns null and fills `error` when the file cannot be made.
std::unique_ptr<WavFile> createWavFile(const std::string& pathUtf8, IoError* error);

class WavWriter {
 public:
  // What a 32-bit size field can describe: 4 GiB minus the header, a whole number of frames.
  static constexpr std::uint64_t kMaxDataBytes = 0xFFFFFFFFull - 36;
  static constexpr std::size_t kHeaderBytes = 44;

  // `maxDataBytes` is only lowered by tests.
  WavWriter(int sampleRate, int channels, std::uint64_t maxDataBytes = kMaxDataBytes);
  ~WavWriter();
  WavWriter(const WavWriter&) = delete;
  WavWriter& operator=(const WavWriter&) = delete;

  // Takes the file and writes the header (with no sound yet).
  bool open(std::unique_ptr<WavFile> file);
  // Frames that still fit before the size limit.
  std::uint64_t room() const;
  // Appends frames (channels samples each, interleaved). Fails without writing when they
  // do not fit within room(), so the caller splits them.
  bool write(const std::int16_t* samples, std::size_t frames);
  // Makes the sizes in the header match what was written so far.
  bool updateHeader();
  // Final header and close. After a failure it still tries to make the header match what
  // was written, and returns false. Safe to call again.
  bool close();

  bool isOpen() const { return file_ != nullptr; }
  std::uint64_t frames() const { return frames_; }
  // After a call returned false: why. The writer stays failed.
  bool failed() const { return failed_; }
  const IoError& error() const { return error_; }

 private:
  bool fail(const IoError& error);
  bool writeHeader(bool report = true);

  int rate_, channels_;
  std::uint64_t maxData_;
  std::unique_ptr<WavFile> file_;
  std::uint64_t frames_ = 0;
  bool failed_ = false;
  IoError error_;
};

}  // namespace backhaul
