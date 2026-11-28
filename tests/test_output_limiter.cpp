#include <cmath>
#include <vector>

#include "check.h"
#include "core/audio_mixer.h"
#include "core/output_limiter.h"

using backhaul::OutputLimiter;

namespace {

float loudest(const std::vector<float>& v, int channels, int channel) {
  float m = 0.0f;
  for (std::size_t i = static_cast<std::size_t>(channel); i < v.size(); i += static_cast<std::size_t>(channels)) m = std::max(m, std::fabs(v[i]));
  return m;
}

}  // namespace

void testOutputLimiter() {
  const float ceiling = std::pow(10.0f, OutputLimiter::kCeilingDb / 20.0f);
  {  // quiet sound passes untouched
    OutputLimiter l;
    std::vector<float> v(2 * 480, 0.5f);
    l.process(v.data(), 480, 2);
    CHECK(v[0] == 0.5f && v[959] == 0.5f && !l.takeActed(0) && !l.takeActed(1));
  }
  {  // too loud: never above the ceiling, from the very first sample; only that channel is touched
    OutputLimiter l;
    std::vector<float> v(2 * 4800);
    for (std::size_t i = 0; i < 4800; ++i) {
      v[2 * i] = 1.8f * std::sin(static_cast<float>(i) * 0.13f);
      v[2 * i + 1] = 0.3f;
    }
    l.process(v.data(), 4800, 2);
    CHECK(loudest(v, 2, 0) <= ceiling + 1e-6f && loudest(v, 2, 0) > ceiling * 0.95f);
    CHECK(v[1] == 0.3f && l.takeActed(0) && !l.takeActed(1) && !l.takeActed(0));  // read once
    // Then quiet again: the level comes back (most of the way within twice the release time).
    std::vector<float> after(2 * 14400, 0.1f);
    l.process(after.data(), 14400, 2);
    CHECK(after[0] < 0.07f && after[2 * 14399] > 0.09f && !l.takeActed(0));
  }
  {  // a broken sample is silence, not a bang
    OutputLimiter l;
    float v[2] = {std::nanf(""), INFINITY};
    l.process(v, 2, 1);
    CHECK(v[0] == 0.0f && v[1] <= ceiling);
    float next[1] = {0.5f};
    l.process(next, 1, 1);
    CHECK(std::isfinite(next[0]));
  }
  {  // switched off: what comes is what goes
    OutputLimiter l;
    l.setEnabled(false);
    std::vector<float> v(480, 1.5f);
    l.process(v.data(), 480, 1);
    CHECK(v[0] == 1.5f && !l.takeActed(0));
  }
  {  // in the mixer: two loud people on one channel do not go over; one held is not heard
    backhaul::AudioMixer m(2);
    m.setChannels(0, 0b1);
    m.setChannels(1, 0b1);
    const std::vector<std::int16_t> loud(4800, 20000);  // each alone is below the ceiling, both together are not
    std::vector<float> out(4800);
    auto block = [&] {
      m.push(0, loud.data(), loud.size(), 48000);
      m.push(1, loud.data(), loud.size(), 48000);
      m.render(out.data(), 4800, 1);
    };
    block();
    block();
    CHECK(loudest(out, 1, 0) <= ceiling + 1e-6f && m.limiter().takeActed(0));
    m.setHeld(1, true);
    for (int i = 0; i < 6; ++i) block();  // the limiter lets go again
    CHECK(std::fabs(out[4799] - 20000.0f / 32768.0f) < 0.01f && !m.limiter().takeActed(0));  // only the one left
    CHECK(m.takePeak(1) > 0.6f);  // its meter still moves
  }
}
