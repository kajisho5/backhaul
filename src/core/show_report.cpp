#include "core/show_report.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace backhaul {

namespace {

constexpr int kLastKind = static_cast<int>(LogKind::SlotFree);

bool isSlotKind(LogKind k) { return k == LogKind::SlotLost || k == LogKind::SlotBack || k == LogKind::SlotFree; }

double dbOf(float peak) { return 20.0 * std::log10(static_cast<double>(peak)); }

// The silence that is going on ends (at the time of its last silent measurement).
void closeSilence(ShowLevels::Slot& s) {
  if (s.silentSinceMs < 0) return;
  const std::int64_t length = s.lastSilentAtMs - s.silentSinceMs;
  s.longestSilenceMs = std::max(s.longestSilenceMs, length);
  if (length >= kLongSilenceMs) s.longSilenceTotalMs += length;
  s.silentSinceMs = -1;
}

struct SlotWalk {
  SlotReport out;
  bool lost = false;
  bool paused = false;  // lost, but this PC is out of the meeting, so the time is not counted
  std::int64_t since = 0;
};

}  // namespace

bool ShowLevels::add(int slot, std::int64_t atMs, float peak, bool active) {
  if (slot < 1 || slot > kMostSlots || atMs <= 0 || !std::isfinite(peak) || peak < 0.0f) {
    ++ignored_;
    return false;
  }
  Slot& s = slots_[slot];
  if (s.lastAtMs != 0 && atMs <= s.lastAtMs) {
    ++ignored_;
    return false;
  }
  const bool follows = s.lastActive && active && atMs - s.lastAtMs <= kMostGapMs;
  if (follows) s.measuredMs += atMs - s.lastAtMs;
  if (!follows) closeSilence(s);  // a break in the measuring ends a silence
  s.lastAtMs = atMs;
  s.lastActive = active;
  if (!active) {
    closeSilence(s);
    return true;
  }
  const float clamped = std::min(peak, 1.0f);
  ++s.measurements;
  s.peak = std::max(s.peak, clamped);
  if (clamped < kSilentBelow) {
    if (s.silentSinceMs < 0) s.silentSinceMs = atMs;
    s.lastSilentAtMs = atMs;
  } else {
    closeSilence(s);
    ++s.soundMeasurements;
    s.soundDbSum += dbOf(clamped);
  }
  return true;
}

ShowReport summarize(const std::deque<LogEntry>& entries, const ShowLevels& levels, std::int64_t nowMs) {
  ShowReport report;
  report.ignoredLines = levels.ignored();
  std::vector<LogEntry> lines;
  lines.reserve(entries.size());
  for (const LogEntry& e : entries) {
    const bool kindOk = static_cast<int>(e.kind) >= 0 && static_cast<int>(e.kind) <= kLastKind;
    const bool slotOk = !kindOk || !isSlotKind(e.kind) || (e.slot >= 1 && e.slot <= kMostSlots);
    if (e.atMs <= 0 || !kindOk || !slotOk) {
      ++report.ignoredLines;
      continue;
    }
    lines.push_back(e);
  }
  std::stable_sort(lines.begin(), lines.end(), [](const LogEntry& a, const LogEntry& b) { return a.atMs < b.atMs; });
  report.hasRecords = !lines.empty() || !levels.empty();
  if (lines.empty() && levels.empty()) return report;

  // Was this PC in the meeting before the first line? Yes, unless its first word about the
  // meeting is that it came in (the log keeps only the latest lines, so a start may be gone).
  bool inMeeting = true;
  for (const LogEntry& e : lines) {
    if (e.kind == LogKind::MeetingJoined || e.kind == LogKind::MeetingLeft || e.kind == LogKind::MeetingDropped) {
      inMeeting = e.kind != LogKind::MeetingJoined;
      break;
    }
  }
  std::int64_t last = nowMs;
  bool lastWasLeft = false;
  for (const LogEntry& e : lines) {
    if (e.kind == LogKind::MeetingJoined && !report.hasStart) {
      report.hasStart = true;
      report.startMs = e.atMs;
    }
    if (e.kind == LogKind::MeetingJoined || e.kind == LogKind::MeetingDropped) lastWasLeft = false;
    if (e.kind == LogKind::MeetingLeft) {
      lastWasLeft = true;
      last = e.atMs;
    }
  }
  if (lastWasLeft) {
    report.ended = true;
  } else {
    last = std::max(nowMs, lines.empty() ? nowMs : lines.back().atMs);
  }
  report.endMs = last;

  std::map<int, SlotWalk> walk;
  std::int64_t dropSince = -1;
  const auto pauseAll = [&walk](std::int64_t at) {
    for (auto& [number, w] : walk) {
      if (!w.lost || w.paused) continue;
      w.out.lostMs += at - w.since;
      w.paused = true;
    }
  };
  for (const LogEntry& e : lines) {
    switch (e.kind) {
      case LogKind::MeetingJoined:
        if (dropSince >= 0) report.dropMs += e.atMs - dropSince;
        dropSince = -1;
        inMeeting = true;
        for (auto& [number, w] : walk) {
          if (w.lost && w.paused) {
            w.paused = false;
            w.since = e.atMs;
          }
        }
        break;
      case LogKind::MeetingDropped:
        ++report.dropCount;
        if (dropSince < 0) dropSince = e.atMs;
        inMeeting = false;
        pauseAll(e.atMs);
        break;
      case LogKind::MeetingLeft:
        if (dropSince >= 0) report.dropMs += e.atMs - dropSince;
        dropSince = -1;
        inMeeting = false;
        pauseAll(e.atMs);
        break;
      case LogKind::AudioLost: ++report.audioStopped; break;
      case LogKind::AudioOnSpare: ++report.audioSpare; break;
      case LogKind::Restarted: ++report.restarts; break;
      case LogKind::SlotLost:
      case LogKind::SlotBack:
      case LogKind::SlotFree: {
        SlotWalk& w = walk[e.slot];
        w.out.slot = e.slot;
        w.out.tracked = true;
        if (!e.who.empty()) w.out.name = e.who;
        if (e.kind == LogKind::SlotLost) {
          if (!inMeeting || w.lost) break;  // a slot goes empty when this PC leaves: not the person's doing
          ++w.out.lostCount;
          w.lost = true;
          w.paused = false;
          w.since = e.atMs;
        } else if (w.lost) {
          if (!w.paused) w.out.lostMs += e.atMs - w.since;
          w.lost = false;
          w.paused = false;
        }
        break;
      }
      case LogKind::PersonHere:
      case LogKind::PersonCame:
      case LogKind::PersonLeft:
      case LogKind::AudioBack: break;
    }
  }
  if (dropSince >= 0) {
    report.dropMs += report.endMs - dropSince;
    report.endedDropped = true;
  }
  for (auto& [number, w] : walk) {
    if (!w.lost) continue;
    if (!w.paused) w.out.lostMs += report.endMs - w.since;
    w.out.endedLost = true;
  }
  report.warnings = report.dropCount + report.audioStopped + report.audioSpare + report.restarts;

  for (const auto& [number, level] : levels.bySlot()) {
    SlotWalk& w = walk[number];
    w.out.slot = number;
    if (level.measurements == 0) continue;
    w.out.tracked = true;  // watched while the person was there, so "0 times" is a record
    w.out.hasLevels = true;
    w.out.peak = level.peak;
    w.out.hasSound = level.soundMeasurements > 0;
    if (w.out.hasSound) w.out.averageDb = level.soundDbSum / static_cast<double>(level.soundMeasurements);
    w.out.longestSilenceMs = level.longestSilenceMs;
    w.out.longSilenceTotalMs = level.longSilenceTotalMs;
    if (level.silentSinceMs >= 0) {  // a silence still going on
      const std::int64_t length = level.lastSilentAtMs - level.silentSinceMs;
      w.out.longestSilenceMs = std::max(w.out.longestSilenceMs, length);
      if (length >= kLongSilenceMs) w.out.longSilenceTotalMs += length;
    }
  }
  for (auto& [number, w] : walk) report.perSlot.push_back(std::move(w.out));
  return report;
}

namespace {

std::string two(std::int64_t v) { return (v < 10 ? "0" : "") + std::to_string(v); }

// H:MM:SS (hours may pass 24).
std::string hms(std::int64_t ms) {
  const std::int64_t total = (std::max<std::int64_t>(ms, 0) + 500) / 1000;  // to the nearest second
  return std::to_string(total / 3600) + ":" + two(total / 60 % 60) + ":" + two(total % 60);
}

// -12.3 (one decimal, without the system's locale).
std::string db(double value) {
  const long tenths = std::lround(value * 10.0);
  std::string out = tenths < 0 ? "-" : "";
  const long a = tenths < 0 ? -tenths : tenths;
  return out + std::to_string(a / 10) + "." + std::to_string(a % 10);
}

// One field of the file. Text from outside goes through csvField; a number that this file
// writes itself (-12.3) must stay a number in a spreadsheet, so it is written as it is.
struct Field {
  std::string text;
  bool number = false;
  Field(std::string t) : text(std::move(t)) {}  // NOLINT: text is the usual case
  Field(const char* t) : text(t) {}             // NOLINT
  static Field num(std::string t) {
    Field f(std::move(t));
    f.number = true;
    return f;
  }
};

void row(std::string& out, const std::vector<Field>& fields) {
  for (std::size_t i = 0; i < fields.size(); ++i) {
    if (i > 0) out += ',';
    out += fields[i].number ? fields[i].text : csvField(fields[i].text);
  }
  out += "\r\n";
}

}  // namespace

std::string reportCsv(const ShowReport& r, const std::function<std::string(std::int64_t)>& time,
                      const std::function<std::string(ReportWord)>& words) {
  using W = ReportWord;
  const std::string none = words(W::NotRecorded);
  std::string out;
  row(out, {words(W::Title)});
  out += "\r\n";
  if (!r.hasRecords) {
    row(out, {words(W::Records), none});
    return out;
  }
  row(out, {words(W::Item), words(W::Value)});
  row(out, {words(W::Start), r.hasStart ? time(r.startMs) : none});
  if (r.hasStart) {
    row(out, {words(W::End), r.ended ? time(r.endMs) : time(r.endMs) + words(W::EndStillIn)});
    row(out, {words(W::Length), hms(r.endMs - r.startMs)});
  } else {
    row(out, {words(W::End), none});
    row(out, {words(W::Length), none});
  }
  row(out, {words(W::DropCount), std::to_string(r.dropCount)});
  row(out, {words(W::DropTime), hms(r.dropMs) + (r.endedDropped ? words(W::DropEnded) : std::string())});
  row(out, {words(W::Warnings), std::to_string(r.warnings)});
  row(out, {words(W::WarnDrop), std::to_string(r.dropCount)});
  row(out, {words(W::WarnAudio), std::to_string(r.audioStopped)});
  row(out, {words(W::WarnSpare), std::to_string(r.audioSpare)});
  row(out, {words(W::WarnRestart), std::to_string(r.restarts)});
  out += "\r\n";
  row(out, {words(W::PerSlot)});
  if (r.perSlot.empty()) {
    row(out, {none});
  } else {
    row(out, {words(W::ColSlot), words(W::ColName), words(W::ColLostCount), words(W::ColLostTime), words(W::ColPeak),
              words(W::ColAverage), words(W::ColLongest), words(W::ColLongTotal), words(W::ColNote)});
    for (const SlotReport& s : r.perSlot) {
      Field peak = none, average = none, longest = none, longTotal = none;
      if (s.hasLevels) {
        peak = s.peak > 0.0f ? Field::num(db(dbOf(s.peak))) : Field(words(W::Silent));
        average = s.hasSound ? Field::num(db(s.averageDb)) : Field(words(W::NoSound));
        longest = hms(s.longestSilenceMs);
        longTotal = hms(s.longSilenceTotalMs);
      }
      row(out, {std::to_string(s.slot), s.name, s.tracked ? std::to_string(s.lostCount) : none,
                s.tracked ? hms(s.lostMs) : none, peak, average, longest, longTotal,
                s.endedLost ? words(W::NoteEndedLost) : std::string()});
    }
  }
  out += "\r\n";
  row(out, {words(W::NotesHeading)});
  row(out, {words(W::NoteLost)});
  row(out, {words(W::NoteLevel)});
  row(out, {words(W::NoteSilence)});
  if (r.ignoredLines > 0) row(out, {words(W::IgnoredLines), std::to_string(r.ignoredLines)});
  return out;
}

}  // namespace backhaul
