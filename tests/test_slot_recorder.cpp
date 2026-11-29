#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "check.h"
#include "core/audio_mixer.h"
#include "core/record_ring.h"
#include "core/slot_recorder.h"
#include "wav_test_file.h"

using backhaul::AudioMixer;
using backhaul::RecordProblem;
using backhaul::RecordRing;
using backhaul::SlotRecorder;

namespace {

std::uint32_t u32(const std::vector<unsigned char>& b, std::size_t at) {
  return static_cast<std::uint32_t>(b[at]) | (static_cast<std::uint32_t>(b[at + 1]) << 8) | (static_cast<std::uint32_t>(b[at + 2]) << 16) |
         (static_cast<std::uint32_t>(b[at + 3]) << 24);
}
std::int16_t s16(const std::vector<unsigned char>& b, std::size_t at) {
  return static_cast<std::int16_t>(static_cast<std::uint16_t>(b[at] | (b[at + 1] << 8)));
}

// Files in memory, by name; a name can be set to run out of room.
struct Folder {
  std::mutex m;
  std::map<std::string, std::shared_ptr<FakeDisk>> files;
  std::map<std::string, std::uint64_t> capacity;
  std::vector<std::string> refuse;  // names that cannot be created

  SlotRecorder::Opener opener() {
    return [this](const std::string& path, backhaul::IoError* error) -> std::unique_ptr<backhaul::WavFile> {
      std::lock_guard<std::mutex> lock(m);
      for (const auto& r : refuse) {
        if (r == path) {
          error->text = "the folder is gone";
          return nullptr;
        }
      }
      if (files.count(path) != 0) {
        error->text = "the file already exists";
        return nullptr;
      }
      auto disk = std::make_shared<FakeDisk>();
      const auto it = capacity.find(path);
      if (it != capacity.end()) disk->capacity = it->second;
      files[path] = disk;
      return std::make_unique<FakeFile>(disk);
    };
  }
  std::shared_ptr<FakeDisk> file(const std::string& path) {
    std::lock_guard<std::mutex> lock(m);
    const auto it = files.find(path);
    return it == files.end() ? nullptr : it->second;
  }
};

std::vector<RecordRing*> pointers(std::vector<RecordRing>& rings) {
  std::vector<RecordRing*> out;
  for (auto& r : rings) out.push_back(&r);
  return out;
}

// Waits (at most two seconds) for something the recording thread does.
template <typename F>
bool waitFor(F done) {
  for (int i = 0; i < 400; ++i) {
    if (done()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return done();
}

std::vector<float> ramp(std::size_t n, std::size_t from = 0) {
  std::vector<float> v(n);
  for (std::size_t i = 0; i < n; ++i) v[i] = static_cast<float>(static_cast<int>((from + i) % 2000) - 1000) / 1024.0f;
  return v;
}

}  // namespace

void testSlotRecorder() {
  {  // file names: safe for Windows, never half a Japanese character
    CHECK(backhaul::recordingFileName("20261129-100000", "03", "Otter") == "20261129-100000_03_Otter.wav");
    CHECK(backhaul::recordingFileName("s", "1", "a/b:c*d?e\"f<g>h|i\\j") == "s_1_a_b_c_d_e_f_g_h_i_j.wav");
    CHECK(backhaul::recordingFileName("s", "1", "") == "s_1.wav");
    CHECK(backhaul::recordingFileName("s", "1", "ends. ") == "s_1_ends.wav");
    std::string ja;
    for (int i = 0; i < 40; ++i) ja += "\xE3\x81\x82";  // 40 x "あ" = 120 bytes
    const std::string name = backhaul::recordingFileName("s", "1", ja);
    CHECK(name.size() == std::string("s_1_").size() + 60 + 4);  // 20 whole characters
    CHECK(name.substr(4, 60) == std::string(ja, 0, 60));
  }
  {  // the ring: off by default, exact, and a slow reader shows as a count
    RecordRing ring;
    const std::vector<float> v = ramp(100);
    ring.write(v.data(), v.size());
    std::int16_t out[200];
    CHECK(ring.read(out, 200) == 0);  // off: nothing was kept
    ring.setEnabled(true);
    ring.write(v.data(), v.size());
    CHECK(ring.read(out, 200) == 100);
    CHECK(out[0] == -1000 * 32 && out[99] == (99 - 1000) * 32);  // x/1024 * 32768
    const float loud[3] = {2.0f, -2.0f, 1.0f};
    ring.write(loud, 3);
    CHECK(ring.read(out, 3) == 3 && out[0] == 32767 && out[1] == -32768 && out[2] == 32767);
    const std::vector<float> many(RecordRing::kCapacity + 100, 0.5f);
    ring.write(many.data(), many.size());
    CHECK(ring.takeDropped() == 100);
    CHECK(ring.takeDropped() == 0);
    ring.clear();
    CHECK(ring.read(out, 1) == 0);
  }
  {  // a slot is recorded exactly, and only while it was asked for
    std::vector<RecordRing> rings(3);
    Folder folder;
    SlotRecorder rec(pointers(rings));
    rec.setOpener(folder.opener());
    CHECK(!rec.recording(1));
    const std::vector<float> v = ramp(48000);
    rings[1].write(v.data(), 100);  // before start: not kept
    RecordProblem p;
    CHECK(rec.start(1, "a.wav", &p));
    CHECK(rec.recording(1) && !rec.recording(0));
    CHECK(!rec.start(1, "b.wav"));  // already recording
    for (std::size_t at = 0; at < v.size(); at += 480) rings[1].write(v.data() + at, 480);
    CHECK(waitFor([&] { return rec.status(1).seconds >= 1.0; }));
    CHECK(rec.status(1).path == "a.wav");
    CHECK(rec.stop(1));
    CHECK(!rec.recording(1));
    const auto disk = folder.file("a.wav");
    CHECK(disk != nullptr && disk->closed);
    CHECK(disk->bytes.size() == 44 + 96000);
    CHECK(u32(disk->bytes, 40) == 96000 && u32(disk->bytes, 4) == 96036);
    bool same = true;
    for (std::size_t i = 0; i < 48000; ++i) same = same && s16(disk->bytes, 44 + i * 2) == static_cast<std::int16_t>(static_cast<int>(v[i] * 32768.0f));
    CHECK(same);
    CHECK(rec.takeProblems().empty());
    CHECK(!rings[1].enabled());
    CHECK(rec.stop(1));  // nothing to stop
    // a second recording of the same slot goes to its own file
    CHECK(rec.start(1, "b.wav"));
    CHECK(rec.stop(1));
    CHECK(folder.file("b.wav") != nullptr && u32(folder.file("b.wav")->bytes, 40) == 0);
  }
  {  // the header is kept right while recording (a cut-off file opens), 5 s apart
    std::vector<RecordRing> rings(1);
    Folder folder;
    SlotRecorder rec(pointers(rings));
    rec.setOpener(folder.opener());
    CHECK(rec.start(0, "long.wav"));
    const std::vector<float> v = ramp(48000);
    for (int s = 0; s < 6; ++s) {
      for (std::size_t at = 0; at < v.size(); at += 4800) {
        rings[0].write(v.data() + at, 4800);
        std::this_thread::sleep_for(std::chrono::microseconds(200));
      }
      CHECK(waitFor([&] { return rec.status(0).seconds >= s + 1.0 - 1e-9; }));
    }
    const auto disk = folder.file("long.wav");
    CHECK(u32(disk->bytes, 40) >= 5u * 96000u);  // the update after 5 s was made, before stopping
    CHECK(u32(disk->bytes, 40) < 6u * 96000u + 1);
    CHECK(rec.stop(0));
    CHECK(u32(disk->bytes, 40) == 6u * 96000u);
  }
  {  // a file at the size limit goes on in the next one; no sound is lost between them
    std::vector<RecordRing> rings(1);
    Folder folder;
    SlotRecorder rec(pointers(rings));
    rec.setOpener(folder.opener());
    rec.setMaxFileBytes(1000);  // 500 frames
    CHECK(rec.start(0, "/x/take.wav"));
    const std::vector<float> v = ramp(1200);
    rings[0].write(v.data(), v.size());
    CHECK(waitFor([&] { return rec.status(0).seconds >= 1200.0 / 48000 - 1e-9; }));
    CHECK(rec.status(0).path == "/x/take_3.wav");
    CHECK(rec.stop(0));
    CHECK(rec.takeProblems().empty());
    const auto a = folder.file("/x/take.wav"), b = folder.file("/x/take_2.wav"), c = folder.file("/x/take_3.wav");
    CHECK(a && b && c);
    if (a && b && c) {
      CHECK(u32(a->bytes, 40) == 1000 && u32(b->bytes, 40) == 1000 && u32(c->bytes, 40) == 400);
      CHECK(s16(a->bytes, 44) == static_cast<std::int16_t>(v[0] * 32768.0f));
      CHECK(s16(b->bytes, 44) == static_cast<std::int16_t>(v[500] * 32768.0f));  // continues where the first ended
      CHECK(s16(c->bytes, 44 + 199 * 2) == static_cast<std::int16_t>(v[1199] * 32768.0f));
      CHECK(a->closed && b->closed && c->closed);
    }
  }
  {  // a full disk ends that slot's recording with a report; the other slot goes on
    std::vector<RecordRing> rings(2);
    Folder folder;
    folder.capacity["full.wav"] = 44 + 2000;
    SlotRecorder rec(pointers(rings));
    rec.setOpener(folder.opener());
    CHECK(rec.start(0, "full.wav"));
    CHECK(rec.start(1, "fine.wav"));
    const std::vector<float> v = ramp(4800);
    rings[0].write(v.data(), 600);  // fits (1200 of the 2000 bytes)
    rings[1].write(v.data(), v.size());
    CHECK(waitFor([&] { return rec.status(0).seconds >= 600.0 / 48000 - 1e-9; }));
    rings[0].write(v.data(), 1000);  // does not
    CHECK(waitFor([&] { return !rec.recording(0); }));
    CHECK(rec.recording(1));
    const auto problems = rec.takeProblems();
    CHECK(problems.size() == 1);
    if (problems.size() == 1) {
      CHECK(problems[0].source == 0 && problems[0].kind == RecordProblem::Kind::DiskFull);
      CHECK(problems[0].path == "full.wav" && !problems[0].detail.empty());
    }
    CHECK(rec.takeProblems().empty());  // handed out once
    CHECK(!rings[0].enabled());         // no sound is collected for a slot that is not recording
    CHECK(rec.stop(0));                 // already ended: nothing more to report
    CHECK(rec.takeProblems().empty());
    const auto disk = folder.file("full.wav");
    CHECK(disk->closed);
    CHECK(u32(disk->bytes, 40) == 1200 && u32(disk->bytes, 4) == 1236);  // what was kept still opens
    CHECK(rec.stop(1));
    CHECK(u32(folder.file("fine.wav")->bytes, 40) == 9600);
    CHECK(rec.start(0, "again.wav"));  // the slot can be recorded again
    CHECK(rec.stop(0));
  }
  {  // a file that cannot be made is known at once, and nothing is left running
    std::vector<RecordRing> rings(1);
    Folder folder;
    folder.refuse.push_back("gone/a.wav");
    SlotRecorder rec(pointers(rings));
    rec.setOpener(folder.opener());
    RecordProblem p;
    CHECK(!rec.start(0, "gone/a.wav", &p));
    CHECK(p.source == 0 && p.kind == RecordProblem::Kind::CannotOpen && p.path == "gone/a.wav" && p.detail == "the folder is gone");
    CHECK(!rec.recording(0) && !rings[0].enabled());
    CHECK(!rec.start(7, "x.wav"));  // no such slot
    CHECK(rec.takeProblems().empty());
  }
  {  // a failure to write at the start (no room even for the header) is reported to the caller
    std::vector<RecordRing> rings(1);
    Folder folder;
    folder.capacity["tiny.wav"] = 10;
    SlotRecorder rec(pointers(rings));
    rec.setOpener(folder.opener());
    RecordProblem p;
    CHECK(!rec.start(0, "tiny.wav", &p));
    CHECK(p.kind == RecordProblem::Kind::DiskFull);
    CHECK(!rec.recording(0));
  }
  {  // when writing falls behind, the lost sound is counted and shown
    std::vector<RecordRing> rings(1);
    Folder folder;
    SlotRecorder rec(pointers(rings));
    rec.setOpener(folder.opener());
    CHECK(rec.start(0, "slow.wav"));
    const std::vector<float> many(RecordRing::kCapacity * 2, 0.25f);
    rings[0].write(many.data(), many.size());  // far more than fits at once
    CHECK(waitFor([&] { return rec.status(0).seconds > 0.0 && rec.status(0).droppedFrames > 0; }));
    CHECK(rec.stop(0));
    CHECK(rec.status(0).droppedFrames > 0);
  }
  {  // leaving the program ends a running recording cleanly
    std::vector<RecordRing> rings(1);
    Folder folder;
    {
      SlotRecorder rec(pointers(rings));
      rec.setOpener(folder.opener());
      CHECK(rec.start(0, "last.wav"));
      const std::vector<float> v = ramp(960);
      rings[0].write(v.data(), v.size());
    }
    const auto disk = folder.file("last.wav");
    CHECK(disk->closed && u32(disk->bytes, 40) == 1920);
  }
  {  // the mixer's copy: off unless asked, taken after conversion, and the output is the same either way
    AudioMixer plain(2), recorded(2);
    CHECK(plain.recordRing(2) == nullptr && plain.recordRing(-1) == nullptr);
    CHECK(!recorded.recordRing(0)->enabled());
    recorded.recordRing(0)->setEnabled(true);
    std::vector<std::int16_t> in(960);
    for (std::size_t i = 0; i < in.size(); ++i) in[i] = static_cast<std::int16_t>((i % 100) * 100 - 5000);
    for (AudioMixer* m : {&plain, &recorded}) {
      m->setChannels(0, 1);
      for (int k = 0; k < 10; ++k) CHECK(m->push(0, in.data(), in.size(), 48000));
    }
    std::vector<float> a(480 * 2), b(480 * 2);
    bool identical = true;
    for (int k = 0; k < 10; ++k) {
      plain.render(a.data(), 480, 2);
      recorded.render(b.data(), 480, 2);
      identical = identical && a == b;
    }
    CHECK(identical);
    std::vector<std::int16_t> got(20000);
    const std::size_t n = recorded.recordRing(0)->read(got.data(), got.size());
    CHECK(n == 9600);
    CHECK(got[0] == in[0] && got[959] == in[959] && got[960] == in[0]);  // exactly what arrived
    CHECK(plain.recordRing(0)->read(got.data(), got.size()) == 0);
    // 32 kHz arrives as 48 kHz in the copy
    AudioMixer other(1);
    other.recordRing(0)->setEnabled(true);
    std::vector<std::int16_t> low(320, 1000);
    for (int k = 0; k < 10; ++k) CHECK(other.push(0, low.data(), low.size(), 32000));
    const std::size_t m = other.recordRing(0)->read(got.data(), got.size());
    CHECK(m > 4700 && m <= 4800);
  }
}
