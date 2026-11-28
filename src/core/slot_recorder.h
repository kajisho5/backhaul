// Records slots to WAV files, one file per slot. The sound arrives through each slot's
// RecordRing (filled on the sound's thread, which never waits); a thread of its own takes
// it out and writes it, so disk delays cannot reach the output. Everything here is off
// until start() is called for a slot.
//
// A file that reaches the size limit of WAV (4 GiB, about 11 hours of one slot) is closed
// and the recording goes on in a new file with "_2", "_3" ... before the ending.
//
// Whatever goes wrong (folder gone, disk full, drive removed) stops that slot's recording,
// keeps what was written, and is handed out by takeProblems() for the screen to show.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "core/record_ring.h"
#include "core/wav_writer.h"

namespace backhaul {

struct RecordProblem {
  enum class Kind { CannotOpen, DiskFull, WriteFailed };
  int source = 0;
  Kind kind = Kind::WriteFailed;
  std::string path;    // the file the problem is about
  std::string detail;  // what the system said
};

struct RecordStatus {
  bool recording = false;
  double seconds = 0.0;          // length written so far (all files of this recording)
  std::uint64_t droppedFrames = 0;  // sound lost because writing fell behind
  std::string path;              // the file being written now
};

// A file name for a recording: "<stamp>_<slot number>_<label>.wav", with the label made
// safe for file names (no characters Windows refuses, not too long).
std::string recordingFileName(const std::string& stamp, const std::string& slotNumber, const std::string& label);

class SlotRecorder {
 public:
  static constexpr int kRate = 48000;
  static constexpr double kHeaderEverySeconds = 5.0;

  // One ring per slot; not owned, must outlive this object.
  explicit SlotRecorder(std::vector<RecordRing*> rings);
  ~SlotRecorder();
  SlotRecorder(const SlotRecorder&) = delete;
  SlotRecorder& operator=(const SlotRecorder&) = delete;

  using Opener = std::function<std::unique_ptr<WavFile>(const std::string& pathUtf8, IoError* error)>;
  // For tests: how files are made, and how large one may grow. Before the first start().
  void setOpener(Opener opener) { opener_ = std::move(opener); }
  void setMaxFileBytes(std::uint64_t bytes) { maxFileBytes_ = bytes; }

  // Starts recording slot `source` into a new file. The file is created now, so that a
  // folder that cannot be written is known at once: returns false and says why in
  // `problem` (when given). Does nothing and returns false while the slot is recording.
  bool start(int source, const std::string& pathUtf8, RecordProblem* problem = nullptr);
  // Writes what is waiting, fixes the header, closes the file. Returns false (and adds to
  // takeProblems()) when that failed; the file keeps what was written before.
  bool stop(int source);
  void stopAll();

  bool recording(int source) const;
  RecordStatus status(int source) const;
  // Problems since the last call, oldest first. Each one ended that slot's recording.
  std::vector<RecordProblem> takeProblems();

 private:
  // What the screen reads; never behind the lock the writing thread holds while it writes.
  struct Live {
    std::atomic<bool> recording{false};
    std::atomic<std::uint64_t> frames{0}, dropped{0};
  };
  struct Track {
    bool active = false;
    std::string basePath, path;
    std::unique_ptr<WavWriter> writer;
    int part = 1;
    std::uint64_t doneFrames = 0;  // in files already closed
    std::uint64_t sinceHeader = 0;
    std::uint64_t dropped = 0;
  };

  void run();
  // Moves what is waiting for `source` to its file. Locked by the caller. False after a problem.
  bool drain(int source);
  bool writeFrames(int source, const std::int16_t* samples, std::size_t frames);
  bool nextPart(int source);
  void problem(int source, RecordProblem::Kind kind, const std::string& path, const IoError& error);
  void finish(int source);

  std::vector<RecordRing*> rings_;
  std::vector<Track> tracks_;
  std::vector<Live> live_;
  mutable std::mutex infoM_;  // only for the two strings below; held for a moment
  std::vector<std::string> paths_;
  Opener opener_;
  std::uint64_t maxFileBytes_ = WavWriter::kMaxDataBytes;

  mutable std::mutex m_;  // the tracks and their files; never taken by the sound's thread
  std::condition_variable wake_;
  bool quit_ = false;
  int active_ = 0;
  std::vector<RecordProblem> problems_;  // under infoM_
  std::vector<std::int16_t> block_;
  std::thread thread_;
};

}  // namespace backhaul
