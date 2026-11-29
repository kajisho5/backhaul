#include <cmath>
#include <cstdint>
#include <deque>
#include <string>

#include "check.h"
#include "core/show_report.h"

using namespace backhaul;

namespace {

constexpr std::int64_t kSec = 1000;
constexpr std::int64_t kMin = 60 * kSec;
constexpr std::int64_t kHour = 60 * kMin;
// 2030-01-01 00:00:00 UTC, so that every time below is a plain offset from a known moment.
constexpr std::int64_t kT0 = 1893456000000LL;

std::string at(std::int64_t ms) { return "t" + std::to_string(ms - kT0); }

// The words of the report, as plain names, so that the test reads what the file says.
std::string words(ReportWord w) {
  static const char* const names[] = {"title", "records", "none", "item", "value", "start", "end", "(still in)", "length",
                                      "drops", "drop-time", "(ended cut off)", "warnings", "w-drop", "w-audio", "w-spare",
                                      "w-restart", "per-slot", "c-slot", "c-name", "c-lost", "c-lost-time", "c-peak", "c-avg",
                                      "c-longest", "c-long-total", "c-note", "silent", "no-sound", "ended-lost", "notes",
                                      "n-lost", "n-level", "n-silence", "ignored"};
  return names[static_cast<int>(w)];
}

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

const SlotReport* find(const ShowReport& r, int slot) {
  for (const SlotReport& s : r.perSlot) {
    if (s.slot == slot) return &s;
  }
  return nullptr;
}

void add(std::deque<LogEntry>& log, std::int64_t atMs, LogKind kind, const std::string& who = {}, int slot = 0) {
  log.push_back({atMs, kind, who, slot});
}

// A measurement every 100 ms from `from` for `length`, all at `peak`.
void feed(ShowLevels& levels, int slot, std::int64_t from, std::int64_t length, float peak, bool active = true) {
  for (std::int64_t t = from; t <= from + length; t += 100) levels.add(slot, t, peak, active);
}

}  // namespace

void testShowReport() {
  // Nothing recorded: every item says so, and no number is made up.
  {
    const std::deque<LogEntry> log;
    const ShowLevels levels;
    const ShowReport r = summarize(log, levels, kT0 + kHour);
    CHECK(!r.hasRecords && r.perSlot.empty() && r.warnings == 0);
    const std::string text = reportCsv(r, at, words);
    CHECK(has(text, "records,none"));
    CHECK(!has(text, "length"));
  }

  // One cut-off: 1 time, 30 s out of reach, a person who spoke at -20 dBFS and was silent for 12 s.
  {
    std::deque<LogEntry> log;
    add(log, kT0, LogKind::MeetingJoined, "Sample Conference");
    add(log, kT0 + 10 * kMin, LogKind::SlotLost, "Otter One", 1);
    add(log, kT0 + 10 * kMin + 30 * kSec, LogKind::SlotBack, "Otter One", 1);
    add(log, kT0 + kHour, LogKind::MeetingLeft);
    ShowLevels levels;
    feed(levels, 1, kT0 + 1 * kMin, 5 * kSec, 0.1f);            // -20 dBFS
    feed(levels, 1, kT0 + 1 * kMin + 5100, 12 * kSec, 0.0f);    // silence for 12 s
    feed(levels, 1, kT0 + 1 * kMin + 17200, 2 * kSec, 0.2f);    // louder, about -14 dBFS
    const ShowReport r = summarize(log, levels, kT0 + 2 * kHour);
    CHECK(r.hasRecords && r.hasStart && r.ended);
    CHECK(r.endMs - r.startMs == kHour);  // the end is the time of leaving, not the time of the report
    CHECK(r.dropCount == 0 && r.warnings == 0);
    const SlotReport* s = find(r, 1);
    CHECK(s != nullptr && s->name == "Otter One" && s->lostCount == 1 && s->lostMs == 30 * kSec && !s->endedLost);
    CHECK(s != nullptr && s->hasLevels && s->hasSound);
    if (s != nullptr) {
      CHECK_NEAR(s->peak, 0.2, 1e-6);
      // 51 measurements at -20 dB and 21 at -13.98 dB.
      CHECK_NEAR(s->averageDb, (51 * -20.0 + 21 * 20.0 * std::log10(0.2)) / 72.0, 1e-3);
      CHECK(s->longestSilenceMs == 12 * kSec);  // from the first to the last silent measurement
      CHECK(s->longSilenceTotalMs == s->longestSilenceMs);
    }
    const std::string text = reportCsv(r, at, words);
    CHECK(has(text, "end,t3600000\r\n"));
    CHECK(has(text, "length,1:00:00\r\n"));
    CHECK(has(text, "1,Otter One,1,0:00:30,-14.0,-18.2,0:00:12,0:00:12,\r\n"));
    CHECK(has(text, "warnings,0"));
  }

  // Cut off and never back: the time runs to the end and is said to.
  {
    std::deque<LogEntry> log;
    add(log, kT0, LogKind::MeetingJoined);
    add(log, kT0 + 50 * kMin, LogKind::SlotLost, "Otter Two", 2);
    add(log, kT0 + kHour, LogKind::MeetingLeft);  // leaving ends the count
    const ShowReport r = summarize(log, ShowLevels(), kT0 + 5 * kHour);
    const SlotReport* s = find(r, 2);
    CHECK(s != nullptr && s->lostCount == 1 && s->lostMs == 10 * kMin && s->endedLost);
    CHECK(s != nullptr && !s->hasLevels);
    const std::string text = reportCsv(r, at, words);
    CHECK(has(text, "2,Otter Two,1,0:10:00,none,none,none,none,ended-lost"));

    // The show has not ended: it runs to the time of the report, and the report says so.
    std::deque<LogEntry> running;
    add(running, kT0, LogKind::MeetingJoined);
    add(running, kT0 + 50 * kMin, LogKind::SlotLost, "Otter Two", 2);
    const ShowReport w = summarize(running, ShowLevels(), kT0 + kHour);
    CHECK(!w.ended && w.endMs == kT0 + kHour);
    const SlotReport* t = find(w, 2);
    CHECK(t != nullptr && t->lostMs == 10 * kMin && t->endedLost);
    CHECK(has(reportCsv(w, at, words), "(still in)"));
  }

  // Several slots, in order of their numbers; warnings counted by kind; this PC's own drop
  // is not the persons' doing.
  {
    std::deque<LogEntry> log;
    add(log, kT0, LogKind::MeetingJoined);
    add(log, kT0 + 1 * kMin, LogKind::SlotLost, "Otter Three", 3);
    add(log, kT0 + 2 * kMin, LogKind::SlotBack, "Otter Three", 3);
    add(log, kT0 + 3 * kMin, LogKind::SlotLost, "Otter One", 1);
    add(log, kT0 + 4 * kMin, LogKind::SlotBack, "Otter One", 1);
    add(log, kT0 + 5 * kMin, LogKind::SlotLost, "Otter One", 1);
    add(log, kT0 + 6 * kMin, LogKind::SlotBack, "Otter One", 1);
    add(log, kT0 + 10 * kMin, LogKind::AudioLost, "Device A");
    add(log, kT0 + 10 * kMin + kSec, LogKind::AudioOnSpare, "Device B");
    add(log, kT0 + 20 * kMin, LogKind::MeetingDropped);
    add(log, kT0 + 20 * kMin, LogKind::SlotLost, "Otter Two", 2);   // the drop emptied the slot
    add(log, kT0 + 22 * kMin, LogKind::MeetingJoined);
    add(log, kT0 + 25 * kMin, LogKind::Restarted);
    add(log, kT0 + 30 * kMin, LogKind::PersonCame, "Otter Four");   // other kinds do not matter here
    add(log, kT0 + kHour, LogKind::MeetingLeft);
    const ShowReport r = summarize(log, ShowLevels(), kT0 + 2 * kHour);
    CHECK(r.perSlot.size() == 3 && r.perSlot[0].slot == 1 && r.perSlot[1].slot == 2 && r.perSlot[2].slot == 3);
    CHECK(r.perSlot[0].lostCount == 2 && r.perSlot[0].lostMs == 2 * kMin);
    CHECK(r.perSlot[1].lostCount == 0 && r.perSlot[1].lostMs == 0 && !r.perSlot[1].endedLost);
    CHECK(r.perSlot[2].lostCount == 1 && r.perSlot[2].lostMs == 1 * kMin);
    CHECK(r.dropCount == 1 && r.dropMs == 2 * kMin && !r.endedDropped);
    CHECK(r.audioStopped == 1 && r.audioSpare == 1 && r.restarts == 1 && r.warnings == 4);
    const std::string text = reportCsv(r, at, words);
    CHECK(has(text, "drops,1\r\n"));
    CHECK(has(text, "warnings,4\r\n"));
  }

  // A person out of reach when this PC drops: the time while this PC was out is not theirs.
  {
    std::deque<LogEntry> log;
    add(log, kT0, LogKind::MeetingJoined);
    add(log, kT0 + 10 * kMin, LogKind::SlotLost, "Otter One", 1);
    add(log, kT0 + 12 * kMin, LogKind::MeetingDropped);
    add(log, kT0 + 17 * kMin, LogKind::MeetingJoined);
    add(log, kT0 + 20 * kMin, LogKind::SlotBack, "Otter One", 1);
    const ShowReport r = summarize(log, ShowLevels(), kT0 + 30 * kMin);
    const SlotReport* s = find(r, 1);
    CHECK(s != nullptr && s->lostCount == 1 && s->lostMs == 2 * kMin + 3 * kMin && !s->endedLost);
    CHECK(r.dropMs == 5 * kMin);
  }

  // This PC still cut off at the end.
  {
    std::deque<LogEntry> log;
    add(log, kT0, LogKind::MeetingJoined);
    add(log, kT0 + 10 * kMin, LogKind::MeetingDropped);
    const ShowReport r = summarize(log, ShowLevels(), kT0 + 15 * kMin);
    CHECK(r.dropCount == 1 && r.dropMs == 5 * kMin && r.endedDropped && !r.ended);
    CHECK(has(reportCsv(r, at, words), "(ended cut off)"));
  }

  // Lines that cannot be right are left out and counted; the rest is used.
  {
    std::deque<LogEntry> log;
    add(log, kT0, LogKind::MeetingJoined);
    add(log, 0, LogKind::AudioLost);                                    // no time
    add(log, -5, LogKind::AudioLost);                                   // a time before 1970
    log.push_back({kT0 + kMin, static_cast<LogKind>(99), "x", 0});      // a kind that does not exist
    add(log, kT0 + kMin, LogKind::SlotLost, "Otter One", 0);            // a slot line without a slot
    add(log, kT0 + kMin, LogKind::SlotLost, "Otter One", 500);          // a slot that does not exist
    add(log, kT0 + 2 * kMin, LogKind::SlotLost, "Otter One", 1);
    add(log, kT0 + 3 * kMin, LogKind::SlotBack, "Otter One", 1);
    ShowLevels levels;
    CHECK(!levels.add(0, kT0, 0.5f, true) && !levels.add(65, kT0, 0.5f, true));
    CHECK(!levels.add(1, 0, 0.5f, true) && !levels.add(1, kT0, -0.5f, true) && !levels.add(1, kT0, std::nanf(""), true));
    CHECK(levels.add(1, kT0 + 1000, 0.5f, true) && !levels.add(1, kT0 + 1000, 0.5f, true) && !levels.add(1, kT0 + 900, 0.5f, true));
    CHECK(levels.empty() == false && levels.ignored() == 7);
    const ShowReport r = summarize(log, levels, kT0 + kHour);
    CHECK(r.ignoredLines == 7 + 5);
    CHECK(r.perSlot.size() == 1 && r.perSlot[0].lostCount == 1 && r.perSlot[0].lostMs == kMin);
    CHECK(r.warnings == 0);
    CHECK(has(reportCsv(r, at, words), "ignored,12"));
  }

  // Lines out of order (the PC's clock was put back) are put in order.
  {
    std::deque<LogEntry> log;
    add(log, kT0 + 10 * kMin, LogKind::SlotBack, "Otter One", 1);
    add(log, kT0, LogKind::MeetingJoined);
    add(log, kT0 + 5 * kMin, LogKind::SlotLost, "Otter One", 1);
    const ShowReport r = summarize(log, ShowLevels(), kT0 + kHour);
    CHECK(r.perSlot.size() == 1 && r.perSlot[0].lostCount == 1 && r.perSlot[0].lostMs == 5 * kMin);
  }

  // A show across midnight: the length is the time between, and the times carry their dates.
  {
    const std::int64_t late = kT0 + 23 * kHour + 50 * kMin;  // 23:50 on the first day
    std::deque<LogEntry> log;
    add(log, late, LogKind::MeetingJoined);
    add(log, late + 5 * kMin, LogKind::SlotLost, "Otter One", 1);  // 23:55
    add(log, late + 35 * kMin, LogKind::SlotBack, "Otter One", 1); // 00:25 the next day
    add(log, late + 40 * kMin, LogKind::MeetingLeft);              // 00:30
    ShowLevels levels;
    feed(levels, 1, late, 3 * kSec, 0.5f);
    feed(levels, 1, late + 40 * kMin - 3 * kSec, 3 * kSec, 0.5f);  // across midnight, a gap in between
    const ShowReport r = summarize(log, levels, kT0 + 3 * kHour * 24);
    CHECK(r.endMs - r.startMs == 40 * kMin);
    const SlotReport* s = find(r, 1);
    CHECK(s != nullptr && s->lostMs == 30 * kMin && s->hasSound);
    const auto withDate = [](std::int64_t ms) { return "day" + std::to_string((ms - kT0) / (24 * kHour)) + " " + std::to_string((ms - kT0) % (24 * kHour) / kMin); };
    const std::string text = reportCsv(r, withDate, words);
    CHECK(has(text, "start,day0 1430\r\n"));  // 23:50
    CHECK(has(text, "end,day1 30\r\n"));      // 00:30 the next day
    CHECK(has(text, "length,0:40:00\r\n"));
    CHECK(has(text, "1,Otter One,1,0:30:00,-6.0,-6.0,"));
  }

  // Levels: a muted person and a long gap between measurements are not measured as silence.
  {
    ShowLevels levels;
    feed(levels, 4, kT0, 2 * kSec, 0.5f);
    feed(levels, 4, kT0 + 3 * kSec, 30 * kSec, 0.0f, false);   // muted for 30 s
    feed(levels, 4, kT0 + 40 * kSec, 20 * kSec, 0.0f, true);   // 20 s of silence, going on at the end
    const ShowReport r = summarize(std::deque<LogEntry>(), levels, kT0 + kHour);
    const SlotReport* s = find(r, 4);
    CHECK(r.hasRecords && s != nullptr && s->hasLevels && s->tracked && s->lostCount == 0);
    CHECK(s != nullptr && s->longestSilenceMs == 20 * kSec && s->longSilenceTotalMs == 20 * kSec);
    CHECK(!r.hasStart);
    const std::string text = reportCsv(r, at, words);
    CHECK(has(text, "start,none"));
    CHECK(has(text, "length,none"));
    CHECK(has(text, "4,,0,0:00:00,-6.0,-6.0,0:00:20,0:00:20,\r\n"));

    // A silence shorter than 10 s is not added to the long ones; only silent: no average.
    ShowLevels quiet;
    feed(quiet, 5, kT0, 5 * kSec, 0.0f);
    const ShowReport quietReport = summarize(std::deque<LogEntry>(), quiet, kT0 + kHour);
    const SlotReport* q = find(quietReport, 5);
    CHECK(q != nullptr && q->hasLevels && !q->hasSound && q->longestSilenceMs == 5 * kSec && q->longSilenceTotalMs == 0);
    const std::string quietText = reportCsv(quietReport, at, words);
    CHECK(has(quietText, "silent,no-sound,0:00:05,0:00:00"));
  }

  // Names that a spreadsheet would run as a formula are made harmless.
  {
    std::deque<LogEntry> log;
    add(log, kT0, LogKind::MeetingJoined);
    add(log, kT0 + kMin, LogKind::SlotLost, "=1+1", 1);
    const std::string text = reportCsv(summarize(log, ShowLevels(), kT0 + kHour), at, words);
    CHECK(has(text, "1,'=1+1,1,"));
  }
}
