// Takes each slot's incoming speech and produces the output channels: level, delay,
// and the assignment of slots to channels. Built for three threads that never wait
// for each other: one that delivers audio per slot, one that changes settings, and
// the sound device's thread that calls render().
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "core/auto_level.h"
#include "core/delay_line.h"
#include "core/effect_chain.h"
#include "core/output_limiter.h"
#include "core/record_ring.h"
#include "core/resampler.h"
#include "core/test_tone.h"

namespace backhaul {

class AudioMixer {
 public:
  static constexpr int kRate = 48000;       // what render() produces
  static constexpr int kMaxDelayMs = 2000;
  static constexpr int kMaxChannels = 32;

  explicit AudioMixer(int sources);
  ~AudioMixer();

  int sources() const { return static_cast<int>(sources_.size()); }

  // Delivery thread (one at a time per source). 16-bit samples; with two channels the
  // left one is used. Accepts 48 kHz and 32 kHz. Returns false for anything else.
  bool push(int source, const std::int16_t* samples, std::size_t frames, int sampleRate, int channels = 1);
  // Forget what is waiting for this source (the person left or was replaced).
  void flush(int source);

  // Settings thread.
  void setGainDb(int source, float db);
  void setDelayMs(int source, int ms);
  void setChannels(int source, std::uint32_t mask);  // bit 0 = output channel 1
  // Automatic level: keeps the sound of this source near a target loudness (dBFS, RMS), after
  // its effects and before its level above. Off unless switched on. See AutoLevel.
  void setAutoLevel(int source, bool on, float targetDb);
  // Held by the operator: the source still arrives (and its meter moves) but is not sent out.
  void setHeld(int source, bool held);
  // The all-mix: everyone who is being sent out (level not zero, not held), added after their
  // level, delay and effects, goes out on this output channel as well (0-based). -1 = not sent
  // (the start); then nothing differs from a mixer without it. A slot that is assigned to no
  // channel still counts. If the channel is also assigned to slots, the all-mix is added to
  // theirs. The protection of the outputs covers the sum like any other channel.
  void setAllMixChannel(int channel);
  int allMixChannel() const { return allMix_.load(std::memory_order_relaxed); }
  // Loudest sample since the last call, 0..1, before gain.
  float takePeak(int source);
  // Loudest sample sent to one output channel (0-based) since the last call, 0..1.
  float takeOutputPeak(int channel);

  // The effects one source goes through (after its delay, before its level). Null for an
  // unknown source. See EffectChain for which thread may call what.
  EffectChain* effects(int source);

  // Where a copy of what arrives for this source is left for recording (null for an
  // unknown source). It is taken on the delivery thread right after conversion to 48 kHz:
  // before level, delay, effects and holding, so a recording has what the person said, not
  // what the room heard. Off unless a recorder turns it on; render() never touches it.
  RecordRing* recordRing(int source);

  // The sound-check signal, added to the output channels after the slots (so the output
  // meters show it). Its own comments say which thread may call what.
  TestTone& tone() { return tone_; }

  // The protection of the outputs, last before the device (after the test signal too).
  OutputLimiter& limiter() { return limiter_; }

  // Device thread. Writes frames * channels samples, channel-interleaved.
  void render(float* out, std::size_t frames, int channels);

 private:
  struct Source;
  std::vector<std::unique_ptr<Source>> sources_;
  std::vector<float> scratch_;
  std::vector<float> allMixBus_;
  std::atomic<int> allMix_{-1};
  TestTone tone_;
  OutputLimiter limiter_{kRate};
  std::atomic<float> outputPeak_[kMaxChannels];
};

}  // namespace backhaul
