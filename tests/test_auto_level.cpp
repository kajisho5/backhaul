#include <cmath>
#include <limits>
#include <vector>

#include "check.h"
#include "core/audio_mixer.h"
#include "core/auto_level.h"

using backhaul::AutoLevel;

namespace {

constexpr double kPi = 3.14159265358979323846;

// Feeds `seconds` of a sine wave whose RMS is `rmsDb` (dBFS) in blocks of `block` frames and
// returns the RMS (dBFS) of the last second that came out.
double feed(AutoLevel& a, int rate, double rmsDb, double seconds, std::size_t block = 480, double* phase = nullptr) {
  const double amp = std::pow(10.0, rmsDb / 20.0) * std::sqrt(2.0);
  const std::size_t total = static_cast<std::size_t>(seconds * rate);
  const std::size_t lastSecondFrom = total > static_cast<std::size_t>(rate) ? total - static_cast<std::size_t>(rate) : 0;
  double local = 0.0;
  double& ph = phase != nullptr ? *phase : local;
  double sum = 0.0;
  std::size_t counted = 0;
  std::vector<float> buf(block);
  for (std::size_t done = 0; done < total; done += block) {
    const std::size_t n = std::min(block, total - done);
    for (std::size_t i = 0; i < n; ++i) {
      buf[i] = static_cast<float>(amp * std::sin(ph));
      ph += 2.0 * kPi * 300.0 / rate;
    }
    float* one = buf.data();
    a.process(&one, 1, n);
    if (done >= lastSecondFrom) {
      for (std::size_t i = 0; i < n; ++i) sum += static_cast<double>(buf[i]) * static_cast<double>(buf[i]);
      counted += n;
    }
  }
  return counted == 0 ? -200.0 : 10.0 * std::log10(std::max(sum / static_cast<double>(counted), 1e-20));
}

}  // namespace

void testAutoLevel() {
  const int rates[] = {32000, 44100, 48000, 96000};

  {  // off: the sound is not touched, bit for bit
    AutoLevel a;
    std::vector<float> v(960);
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = 0.3f * std::sin(static_cast<float>(i) * 0.1f);
    const std::vector<float> original = v;
    float* one = v.data();
    a.process(&one, 1, v.size());
    CHECK(v == original && a.currentGainDb() == 0.0f && !a.enabled());
  }

  for (const int rate : rates) {  // a quiet voice is brought up to the target, a loud one down, at every rate
    {
      AutoLevel a(rate);
      a.setEnabled(true);
      a.setTargetDb(-20.0f);
      const double out = feed(a, rate, -30.0, 30.0, static_cast<std::size_t>(rate / 100));
      CHECK_NEAR(out, -20.0, 1.5);
      CHECK(a.currentGainDb() > 7.0f && a.currentGainDb() < AutoLevel::kMaxBoostDb + 0.01f);
    }
    {
      AutoLevel a(rate);
      a.setEnabled(true);
      a.setTargetDb(-20.0f);
      const double out = feed(a, rate, -8.0, 20.0, static_cast<std::size_t>(rate / 100));
      CHECK_NEAR(out, -20.0, 1.5);
      CHECK(a.currentGainDb() < -9.0f);
    }
  }

  {  // the target is followed, and clamped to its range
    AutoLevel a;
    a.setEnabled(true);
    a.setTargetDb(-26.0f);
    CHECK_NEAR(feed(a, 48000, -14.0, 30.0), -26.0, 1.5);
    a.setTargetDb(-5.0f);
    CHECK(a.targetDb() == AutoLevel::kMaxTargetDb);
    a.setTargetDb(-80.0f);
    CHECK(a.targetDb() == AutoLevel::kMinTargetDb);
    a.setTargetDb(std::numeric_limits<float>::quiet_NaN());
    CHECK(a.targetDb() == AutoLevel::kMinTargetDb);
  }

  for (const int rate : rates) {  // silence and room noise are never lifted
    AutoLevel a(rate);
    a.setEnabled(true);
    std::vector<float> zeros(static_cast<std::size_t>(rate), 0.0f);
    float* one = zeros.data();
    for (int i = 0; i < 60; ++i) a.process(&one, 1, zeros.size());  // a minute of digital silence
    CHECK(a.currentGainDb() == 0.0f);
    for (float v : zeros) CHECK(v == 0.0f);
    feed(a, rate, -60.0, 60.0);  // noise far under the gate
    CHECK(a.currentGainDb() == 0.0f);
  }

  {  // after speech, silence holds the gain where it was: it neither climbs nor drifts back
    AutoLevel a;
    a.setEnabled(true);
    double phase = 0.0;
    feed(a, 48000, -32.0, 5.0, 480, &phase);
    const float held = a.currentGainDb();
    CHECK(held > 2.0f);
    feed(a, 48000, -80.0, 30.0, 480, &phase);
    CHECK_NEAR(a.currentGainDb(), held, 0.05);  // at most the last 10 ms of speech still counted
  }

  {  // the boost and the cut stop at their limits
    AutoLevel a;
    a.setEnabled(true);
    a.setTargetDb(-10.0f);
    feed(a, 48000, -44.0, 60.0);  // would need +34 dB
    // Stops at the limit (the dead band may keep it a little short of it), never beyond.
    CHECK(a.currentGainDb() <= AutoLevel::kMaxBoostDb && a.currentGainDb() >= AutoLevel::kMaxBoostDb - AutoLevel::kDeadbandDb - 0.01f);
    AutoLevel b;
    b.setEnabled(true);
    b.setTargetDb(-30.0f);
    feed(b, 48000, -1.0, 60.0);  // would need -29 dB
    CHECK(b.currentGainDb() >= AutoLevel::kMaxCutDb && b.currentGainDb() <= AutoLevel::kMaxCutDb + AutoLevel::kDeadbandDb + 0.01f);
  }

  {  // the gain moves no faster than the limits, and without steps between samples
    AutoLevel a;
    a.setEnabled(true);
    feed(a, 48000, -40.0, 2.0);
    const float g0 = a.currentGainDb();
    feed(a, 48000, -40.0, 1.0);
    CHECK(a.currentGainDb() - g0 <= AutoLevel::kRiseDbPerSecond * 1.0f + 0.05f);  // lifted: at most the rise rate
    AutoLevel b;
    b.setEnabled(true);
    feed(b, 48000, -40.0, 20.0);
    const float top = b.currentGainDb();
    feed(b, 48000, -5.0, 1.0);  // a shout
    CHECK(top - b.currentGainDb() <= AutoLevel::kFallDbPerSecond * 1.0f + 0.05f);
    CHECK(b.currentGainDb() < top);  // but it does turn down

    // No jump from one sample to the next while the gain moves.
    AutoLevel c;
    c.setEnabled(true);
    std::vector<float> ones(48000, 0.01f);  // constant input: the output is the gain itself
    float* one = ones.data();
    c.process(&one, 1, ones.size());
    float biggestStep = 0.0f;
    for (std::size_t i = 1; i < ones.size(); ++i) biggestStep = std::max(biggestStep, std::fabs(ones[i] - ones[i - 1]));
    CHECK(biggestStep < 0.01f * 0.002f);
  }

  {  // block size makes no difference to where it ends up
    AutoLevel a, b;
    a.setEnabled(true);
    b.setEnabled(true);
    feed(a, 48000, -30.0, 10.0, 64);
    feed(b, 48000, -30.0, 10.0, 4800);
    CHECK_NEAR(a.currentGainDb(), b.currentGainDb(), 0.3);
    feed(a, 48000, -30.0, 1.0, 1);  // single-frame calls do not break it
    CHECK_NEAR(a.currentGainDb(), b.currentGainDb(), 0.5);
    CHECK(std::isfinite(a.currentGainDb()));
  }

  {  // NaN, infinity, huge and tiny values do not break it
    AutoLevel a;
    a.setEnabled(true);
    std::vector<float> v(4800);
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = 0.1f * std::sin(static_cast<float>(i) * 0.2f);
    v[10] = std::numeric_limits<float>::quiet_NaN();
    v[20] = std::numeric_limits<float>::infinity();
    v[30] = -std::numeric_limits<float>::infinity();
    v[40] = 1e30f;
    v[50] = std::numeric_limits<float>::denorm_min();
    v[60] = 1e-38f;
    float* one = v.data();
    a.process(&one, 1, v.size());
    for (float x : v) CHECK(std::isfinite(x));
    CHECK(v[10] == 0.0f && v[20] == 0.0f && v[30] == 0.0f);
    CHECK(std::isfinite(a.currentGainDb()));
    std::vector<float> tiny(48000, std::numeric_limits<float>::denorm_min());
    one = tiny.data();
    a.process(&one, 1, tiny.size());
    CHECK(std::isfinite(a.currentGainDb()) && std::isfinite(tiny[100]));
    feed(a, 48000, -20.0, 5.0);  // and it still works afterwards
    CHECK(std::isfinite(a.currentGainDb()));
    a.process(nullptr, 1, 100);  // nothing to work on is not an error
    a.process(&one, 0, 100);
    a.process(&one, 1, 0);
  }

  {  // switching off brings the gain back smoothly; switching on again starts fresh
    AutoLevel a;
    a.setEnabled(true);
    feed(a, 48000, -35.0, 15.0);
    CHECK(a.currentGainDb() > 5.0f);
    a.setEnabled(false);
    std::vector<float> v(48000, 0.02f);
    float* one = v.data();
    a.process(&one, 1, 4800);  // 0.1 s: not back yet, and no step
    CHECK(a.currentGainDb() > 7.0f && a.currentGainDb() < 11.0f);  // 12 dB a second
    for (int i = 0; i < 3; ++i) a.process(&one, 1, v.size());
    CHECK(a.currentGainDb() == 0.0f);
    std::vector<float> w(480, 0.2f);
    one = w.data();
    a.process(&one, 1, w.size());
    CHECK(w[0] == 0.2f && w[479] == 0.2f);  // settled and off: untouched again
  }

  {  // reset forgets the person who spoke before
    AutoLevel a;
    a.setEnabled(true);
    feed(a, 48000, -12.0, 10.0);
    CHECK(a.currentGainDb() < -3.0f);
    a.reset();
    CHECK(a.currentGainDb() == 0.0f);
  }

  {  // two channels get the same gain
    AutoLevel a;
    a.setEnabled(true);
    std::vector<float> l(480, 0.01f), r(480, 0.02f);
    float* both[2] = {l.data(), r.data()};
    for (int i = 0; i < 2000; ++i) {
      std::fill(l.begin(), l.end(), 0.01f);
      std::fill(r.begin(), r.end(), 0.02f);
      a.process(both, 2, 480);
    }
    CHECK_NEAR(r[479] / l[479], 2.0, 1e-4);
    CHECK(l[479] > 0.01f);
  }

  {  // in the mixer: off by default, switched on per source, after the effects and before the level
    using backhaul::AudioMixer;
    const std::size_t block = 480;
    auto run = [&](bool on, int source) {
      AudioMixer m(2);
      m.setChannels(0, 1);
      m.setChannels(1, 2);
      m.setAutoLevel(source, on, -20.0f);
      std::vector<std::int16_t> pcm(block);
      std::vector<float> out(block * 2);
      double phase = 0.0;
      double sum0 = 0.0, sum1 = 0.0;
      for (int b = 0; b < 3000; ++b) {  // 30 s
        for (std::size_t i = 0; i < block; ++i) {
          pcm[i] = static_cast<std::int16_t>(std::lround(1000.0 * std::sin(phase)));  // about -33 dBFS RMS
          phase += 2.0 * kPi * 300.0 / 48000.0;
        }
        m.push(0, pcm.data(), block, 48000);
        m.push(1, pcm.data(), block, 48000);
        m.render(out.data(), block, 2);
        if (b >= 2900) {
          for (std::size_t i = 0; i < block; ++i) {
            sum0 += static_cast<double>(out[2 * i]) * static_cast<double>(out[2 * i]);
            sum1 += static_cast<double>(out[2 * i + 1]) * static_cast<double>(out[2 * i + 1]);
          }
        }
      }
      return std::pair<double, double>{10.0 * std::log10(sum0 / (100.0 * block) + 1e-20), 10.0 * std::log10(sum1 / (100.0 * block) + 1e-20)};
    };
    const auto off = run(false, 0);
    CHECK_NEAR(off.first, -33.0, 0.5);
    CHECK_NEAR(off.second, -33.0, 0.5);
    const auto on = run(true, 0);
    CHECK(on.first > off.first + 8.0);   // source 0 lifted by about the most it may be
    CHECK_NEAR(on.second, off.second, 0.5);  // source 1 untouched
    AudioMixer m(1);
    m.setAutoLevel(5, true, -20.0f);  // an unknown source is ignored
    m.setAutoLevel(-1, true, -20.0f);
  }
}
