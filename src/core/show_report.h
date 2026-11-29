// The report after a show: from what the show log recorded (see show_log.h) and from the
// level of each slot's sound, how many times each slot's person went out of reach and for
// how long, how loud each slot was, how long it stayed silent, and how many warnings there
// were. Only what the records give is counted; what was not recorded is written as "not
// recorded". Nothing here knows Qt, Windows or the meeting service.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/show_log.h"

namespace backhaul {

// Below this peak (-60 dBFS) a slot counts as silent.
inline constexpr float kSilentBelow = 0.001f;
// A silence of at least this long is a long one (it is added up in the report).
inline constexpr std::int64_t kLongSilenceMs = 10000;
// Two level measurements further apart than this are not one stretch of time.
inline constexpr std::int64_t kMostGapMs = 1000;
// Slots are numbered from 1; anything outside 1..kMostSlots is not a slot.
inline constexpr int kMostSlots = 64;

// What the sound of each slot did, added up as it is measured (no list of measurements is
// kept, so a day-long show takes no more room than a short one).
class ShowLevels {
 public:
  struct Slot {
    std::int64_t measuredMs = 0;       // time between measurements that were taken one after the other
    std::int64_t measurements = 0;     // measurements while a person was there, unmuted
    std::int64_t soundMeasurements = 0;  // those that were not silent
    float peak = 0.0f;                 // loudest, 0..1
    double soundDbSum = 0.0;           // of the peaks of the non-silent measurements, in dBFS
    std::int64_t longestSilenceMs = 0;   // the longest silence (the one still going is added by the report)
    std::int64_t longSilenceTotalMs = 0;  // silences of kLongSilenceMs or more, added up
    std::int64_t lastAtMs = 0;
    bool lastActive = false;
    std::int64_t silentSinceMs = -1;   // -1: not in a silence
    std::int64_t lastSilentAtMs = -1;
  };

  // One measurement: the loudest sample (0..1, before level) of a slot since the one before.
  // `active`: a person is in the slot, this PC is in the meeting and the person is not
  // muted (a muted person is silent on purpose, which says nothing about the line).
  // Returns false (and keeps nothing) for a measurement that cannot be right: a slot that
  // does not exist, a time that is not later than the last one of the slot, a peak that is
  // not a number or is negative.
  bool add(int slot, std::int64_t atMs, float peak, bool active);
  const std::map<int, Slot>& bySlot() const { return slots_; }
  std::size_t ignored() const { return ignored_; }
  bool empty() const { return slots_.empty(); }
  void clear() {
    slots_.clear();
    ignored_ = 0;
  }

 private:
  std::map<int, Slot> slots_;
  std::size_t ignored_ = 0;
};

struct SlotReport {
  int slot = 0;
  std::string name;  // the person last seen in the slot; empty when the log has no name
  bool tracked = false;      // the log has lines of this slot (so that "0 times" is a record, not a gap)
  int lostCount = 0;
  std::int64_t lostMs = 0;
  bool endedLost = false;    // the person was out of reach when the show ended
  bool hasLevels = false;    // there are measurements of this slot
  float peak = 0.0f;
  bool hasSound = false;     // at least one measurement was not silent
  double averageDb = 0.0;    // of the peaks of the non-silent measurements
  std::int64_t longestSilenceMs = 0;
  std::int64_t longSilenceTotalMs = 0;
};

struct ShowReport {
  bool hasRecords = false;  // false: nothing was recorded at all
  bool hasStart = false;    // this PC came into a meeting at least once
  std::int64_t startMs = 0, endMs = 0;
  bool ended = false;       // this PC left the meeting for good (else the end is the time of the report)
  int dropCount = 0;        // this PC was cut off from the meeting
  std::int64_t dropMs = 0;
  bool endedDropped = false;  // it was still cut off when the show ended
  int warnings = 0;         // = the four below added up
  int audioStopped = 0, audioSpare = 0, restarts = 0;
  std::vector<SlotReport> perSlot;  // by number
  std::size_t ignoredLines = 0;   // log lines and measurements that could not be right and were left out
};

// `nowMs` is when the report is made (the end of a show that has not ended). Lines that
// cannot be right (a time that is not a time, a kind that does not exist, a slot line
// without a slot) are left out and counted; lines out of order are put in order.
ShowReport summarize(const std::deque<LogEntry>& entries, const ShowLevels& levels, std::int64_t nowMs);

// The words of the report. The caller says them (the report is read by people in either
// language, so the app writes each in both); here they are only named.
enum class ReportWord {
  Title, Records, NotRecorded, Item, Value,
  Start, End, EndStillIn, Length,
  DropCount, DropTime, DropEnded,
  Warnings, WarnDrop, WarnAudio, WarnSpare, WarnRestart,
  PerSlot, ColSlot, ColName, ColLostCount, ColLostTime, ColPeak, ColAverage, ColLongest, ColLongTotal, ColNote,
  Silent, NoSound, NoteEndedLost,
  NotesHeading, NoteLost, NoteLevel, NoteSilence, IgnoredLines,
};

// The report as one text (CSV: opens in a spreadsheet). `time` writes a point in time,
// including the date (a show may pass midnight); `words` gives the label of each word.
std::string reportCsv(const ShowReport& report, const std::function<std::string(std::int64_t)>& time,
                      const std::function<std::string(ReportWord)>& words);

}  // namespace backhaul
