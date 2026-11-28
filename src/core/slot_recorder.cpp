#include "core/slot_recorder.h"

#include <algorithm>
#include <chrono>
#include <cstddef>

namespace backhaul {
namespace {

constexpr std::size_t kBlockFrames = 4800;  // 100 ms
constexpr std::size_t kMaxLabelBytes = 60;

bool refused(unsigned char c) {
  return c < 0x20 || c == 0x7F || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' ||
         c == '>' || c == '|';
}

RecordProblem::Kind kindOf(const IoError& error) {
  return error.diskFull ? RecordProblem::Kind::DiskFull : RecordProblem::Kind::WriteFailed;
}

// "name.wav" -> "name_2.wav"
std::string partPath(const std::string& base, int part) {
  if (part <= 1) return base;
  const std::size_t dot = base.rfind('.');
  const std::size_t slash = base.find_last_of("/\\");
  const bool hasEnding = dot != std::string::npos && (slash == std::string::npos || dot > slash);
  const std::string suffix = "_" + std::to_string(part);
  return hasEnding ? base.substr(0, dot) + suffix + base.substr(dot) : base + suffix;
}

}  // namespace

std::string recordingFileName(const std::string& stamp, const std::string& slotNumber, const std::string& label) {
  std::string safe;
  for (std::size_t i = 0; i < label.size();) {
    const unsigned char lead = static_cast<unsigned char>(label[i]);
    const std::size_t length = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    if (i + length > label.size() || safe.size() + length > kMaxLabelBytes) break;  // never half a character
    if (length == 1 && refused(lead)) {
      safe.push_back('_');
    } else {
      safe.append(label, i, length);
    }
    i += length;
  }
  // Windows does not keep a name's trailing dots and spaces.
  while (!safe.empty() && (safe.back() == '.' || safe.back() == ' ')) safe.pop_back();
  std::string name = stamp + "_" + slotNumber;
  if (!safe.empty()) name += "_" + safe;
  return name + ".wav";
}

SlotRecorder::SlotRecorder(std::vector<RecordRing*> rings)
    : rings_(std::move(rings)),
      tracks_(rings_.size()),
      live_(rings_.size()),
      paths_(rings_.size()),
      opener_([](const std::string& path, IoError* error) { return createWavFile(path, error); }),
      block_(kBlockFrames) {
  thread_ = std::thread([this] { run(); });
}

SlotRecorder::~SlotRecorder() {
  stopAll();
  {
    std::lock_guard<std::mutex> lock(m_);
    quit_ = true;
  }
  wake_.notify_all();
  if (thread_.joinable()) thread_.join();
}

void SlotRecorder::problem(int source, RecordProblem::Kind kind, const std::string& path, const IoError& error) {
  RecordProblem p;
  p.source = source;
  p.kind = kind;
  p.path = path;
  p.detail = error.text;
  std::lock_guard<std::mutex> lock(infoM_);
  problems_.push_back(std::move(p));
}

// Ends a slot's recording after a problem that was reported already; m_ is held. The
// file keeps what it has (closing a failed file adds nothing new to report).
void SlotRecorder::finish(int source) {
  Track& t = tracks_[static_cast<std::size_t>(source)];
  rings_[static_cast<std::size_t>(source)]->setEnabled(false);
  if (t.writer != nullptr) {
    t.writer->close();
    t.writer.reset();
  }
  if (t.active) --active_;
  t.active = false;
  live_[static_cast<std::size_t>(source)].recording.store(false, std::memory_order_release);
}

bool SlotRecorder::start(int source, const std::string& pathUtf8, RecordProblem* out) {
  if (source < 0 || source >= static_cast<int>(tracks_.size())) return false;
  {
    std::lock_guard<std::mutex> lock(m_);
    if (tracks_[static_cast<std::size_t>(source)].active) return false;
  }
  auto fail = [&](RecordProblem::Kind kind, const IoError& error) {
    if (out != nullptr) {
      out->source = source;
      out->kind = kind;
      out->path = pathUtf8;
      out->detail = error.text;
    }
    return false;
  };
  IoError error;
  std::unique_ptr<WavFile> file = opener_(pathUtf8, &error);
  if (file == nullptr) return fail(error.diskFull ? RecordProblem::Kind::DiskFull : RecordProblem::Kind::CannotOpen, error);
  auto writer = std::make_unique<WavWriter>(kRate, 1, maxFileBytes_);
  if (!writer->open(std::move(file))) {
    const IoError why = writer->error();
    writer->close();
    return fail(kindOf(why), why);
  }

  {
    std::lock_guard<std::mutex> lock(m_);
    Track& t = tracks_[static_cast<std::size_t>(source)];
    if (t.active) {  // someone else started it meanwhile
      writer->close();
      return false;
    }
    t = Track{};
    t.active = true;
    t.basePath = t.path = pathUtf8;
    t.writer = std::move(writer);
    ++active_;
    Live& l = live_[static_cast<std::size_t>(source)];
    l.frames.store(0);
    l.dropped.store(0);
    l.recording.store(true, std::memory_order_release);
    {
      std::lock_guard<std::mutex> info(infoM_);
      paths_[static_cast<std::size_t>(source)] = pathUtf8;
    }
    rings_[static_cast<std::size_t>(source)]->clear();
    rings_[static_cast<std::size_t>(source)]->setEnabled(true);
  }
  wake_.notify_all();
  return true;
}

bool SlotRecorder::stop(int source) {
  if (source < 0 || source >= static_cast<int>(tracks_.size())) return true;
  std::lock_guard<std::mutex> lock(m_);
  Track& t = tracks_[static_cast<std::size_t>(source)];
  if (!t.active) return true;
  rings_[static_cast<std::size_t>(source)]->setEnabled(false);
  if (!drain(source)) return false;  // the problem ended it already
  const bool ok = t.writer->close();
  if (!ok) problem(source, kindOf(t.writer->error()), t.path, t.writer->error());
  t.writer.reset();
  --active_;
  t.active = false;
  live_[static_cast<std::size_t>(source)].recording.store(false, std::memory_order_release);
  return ok;
}

void SlotRecorder::stopAll() {
  for (int i = 0; i < static_cast<int>(tracks_.size()); ++i) stop(i);
}

bool SlotRecorder::nextPart(int source) {
  Track& t = tracks_[static_cast<std::size_t>(source)];
  if (!t.writer->close()) {
    problem(source, kindOf(t.writer->error()), t.path, t.writer->error());
    t.writer.reset();
    finish(source);
    return false;
  }
  t.doneFrames += t.writer->frames();
  ++t.part;
  const std::string path = partPath(t.basePath, t.part);
  IoError error;
  std::unique_ptr<WavFile> file = opener_(path, &error);
  auto writer = std::make_unique<WavWriter>(kRate, 1, maxFileBytes_);
  const bool made = file != nullptr;
  if (!made || !writer->open(std::move(file))) {
    if (made) {
      error = writer->error();
      writer->close();
    }
    problem(source, error.diskFull ? RecordProblem::Kind::DiskFull : RecordProblem::Kind::CannotOpen, path, error);
    t.writer.reset();
    finish(source);
    return false;
  }
  t.writer = std::move(writer);
  t.path = path;
  t.sinceHeader = 0;
  std::lock_guard<std::mutex> info(infoM_);
  paths_[static_cast<std::size_t>(source)] = path;
  return true;
}

bool SlotRecorder::writeFrames(int source, const std::int16_t* samples, std::size_t frames) {
  Track& t = tracks_[static_cast<std::size_t>(source)];
  Live& live = live_[static_cast<std::size_t>(source)];
  while (frames > 0) {
    if (t.writer->room() == 0 && !nextPart(source)) return false;
    const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(frames, t.writer->room()));
    if (!t.writer->write(samples, n)) {
      problem(source, kindOf(t.writer->error()), t.path, t.writer->error());
      finish(source);
      return false;
    }
    samples += n;
    frames -= n;
    t.sinceHeader += n;
    live.frames.store(t.doneFrames + t.writer->frames(), std::memory_order_relaxed);
    if (t.sinceHeader >= static_cast<std::uint64_t>(kHeaderEverySeconds * kRate)) {
      t.sinceHeader = 0;
      if (!t.writer->updateHeader()) {
        problem(source, kindOf(t.writer->error()), t.path, t.writer->error());
        finish(source);
        return false;
      }
    }
  }
  return true;
}

bool SlotRecorder::drain(int source) {
  Track& t = tracks_[static_cast<std::size_t>(source)];
  RecordRing& ring = *rings_[static_cast<std::size_t>(source)];
  for (;;) {
    const std::size_t n = ring.read(block_.data(), block_.size());
    const std::uint64_t lost = ring.takeDropped();
    if (lost > 0) {
      t.dropped += lost;
      live_[static_cast<std::size_t>(source)].dropped.store(t.dropped, std::memory_order_relaxed);
    }
    if (n == 0) return true;
    if (!writeFrames(source, block_.data(), n)) return false;
  }
}

void SlotRecorder::run() {
  std::unique_lock<std::mutex> lock(m_);
  while (!quit_) {
    if (active_ == 0) {
      wake_.wait(lock, [this] { return quit_ || active_ > 0; });
      continue;
    }
    for (int i = 0; i < static_cast<int>(tracks_.size()); ++i) {
      if (tracks_[static_cast<std::size_t>(i)].active) drain(i);
    }
    wake_.wait_for(lock, std::chrono::milliseconds(20));
  }
}

bool SlotRecorder::recording(int source) const {
  return source >= 0 && source < static_cast<int>(live_.size()) && live_[static_cast<std::size_t>(source)].recording.load(std::memory_order_acquire);
}

RecordStatus SlotRecorder::status(int source) const {
  RecordStatus s;
  if (source < 0 || source >= static_cast<int>(live_.size())) return s;
  const Live& l = live_[static_cast<std::size_t>(source)];
  s.recording = l.recording.load(std::memory_order_acquire);
  s.seconds = static_cast<double>(l.frames.load(std::memory_order_relaxed)) / kRate;
  s.droppedFrames = l.dropped.load(std::memory_order_relaxed);
  std::lock_guard<std::mutex> info(infoM_);
  s.path = paths_[static_cast<std::size_t>(source)];
  return s;
}

std::vector<RecordProblem> SlotRecorder::takeProblems() {
  std::lock_guard<std::mutex> info(infoM_);
  std::vector<RecordProblem> out;
  out.swap(problems_);
  return out;
}

}  // namespace backhaul
