#include <algorithm>
#include <utility>
#include <cmath>
#include <vector>

#include "check.h"
#include "core/resampler.h"

using namespace backhaul;

namespace {
constexpr double kPi = 3.14159265358979323846;

std::vector<float> sine(double freq, double rate, std::size_t n) {
  std::vector<float> v(n);
  for (std::size_t i = 0; i < n; ++i) v[i] = static_cast<float>(std::sin(2.0 * kPi * freq * static_cast<double>(i) / rate));
  return v;
}

// Signal-to-error ratio in dB of the converted sine against the ideal 48 kHz sine,
// skipping the start-up part where the filter is still filling.
double snrDb(double freq) {
  Resampler r(3, 2);
  const std::vector<float> in = sine(freq, 32000.0, 32000);
  std::vector<float> out;
  r.process(in.data(), in.size(), out);
  const double delay = r.delayInOutputSamples();
  double sig = 0.0, err = 0.0;
  for (std::size_t m = 200; m < out.size(); ++m) {
    const double ideal = std::sin(2.0 * kPi * freq * (static_cast<double>(m) - delay) / 48000.0);
    sig += ideal * ideal;
    err += (out[m] - ideal) * (out[m] - ideal);
  }
  return 10.0 * std::log10(sig / err);
}
}  // namespace

void testResampler() {
  {  // 32 kHz -> 48 kHz makes exactly 1.5x as many samples
    Resampler r(3, 2);
    std::vector<float> in(32000, 0.0f), out;
    r.process(in.data(), in.size(), out);
    CHECK(out.size() == 48000);
  }
  // Speech-band tones come through clean.
  CHECK(snrDb(300.0) > 70.0);
  CHECK(snrDb(1000.0) > 70.0);
  CHECK(snrDb(4000.0) > 70.0);
  CHECK(snrDb(12000.0) > 60.0);

  {  // a steady level stays at the same level (no gain error)
    Resampler r(3, 2);
    std::vector<float> in(4000, 0.25f), out;
    r.process(in.data(), in.size(), out);
    CHECK_NEAR(out[out.size() / 2], 0.25, 1e-4);
    CHECK_NEAR(out.back(), 0.25, 1e-4);
  }
  {  // chunk size must not change the result: 10 ms blocks vs odd sizes vs all at once
    const std::vector<float> in = sine(440.0, 32000.0, 6400);
    Resampler whole(3, 2), blocks(3, 2), odd(3, 2);
    std::vector<float> a, b, c;
    whole.process(in.data(), in.size(), a);
    for (std::size_t i = 0; i < in.size(); i += 320) blocks.process(in.data() + i, 320, b);
    std::size_t i = 0, step = 1;
    while (i < in.size()) {
      const std::size_t n = std::min(step, in.size() - i);
      odd.process(in.data() + i, n, c);
      i += n;
      step = step * 3 % 97 + 1;
    }
    CHECK(a == b);
    CHECK(a == c);
  }
  {  // an empty block is harmless
    Resampler r(3, 2);
    std::vector<float> out;
    r.process(nullptr, 0, out);
    CHECK(out.empty());
  }
  {  // reset starts a fresh stream
    const std::vector<float> in = sine(440.0, 32000.0, 640);
    Resampler r(3, 2);
    std::vector<float> first, second;
    r.process(in.data(), in.size(), first);
    r.reset();
    r.process(in.data(), in.size(), second);
    CHECK(first == second);
  }
  {  // same rate in and out (1/1) is a plain low-pass with the stated delay
    Resampler r(1, 1);
    std::vector<float> in(2000, 1.0f), out;
    r.process(in.data(), in.size(), out);
    CHECK(out.size() == 2000);
    CHECK_NEAR(out.back(), 1.0, 1e-3);
  }
  {  // the counts it announces are the counts it writes, for the rates of the sound devices
    for (const auto& ratio : {std::pair<int, int>{147, 160}, {147, 80}, {2, 1}, {160, 147}, {80, 147}, {1, 2}}) {
      Resampler r(ratio.first, ratio.second);
      const std::vector<float> in = sine(440.0, 48000.0, 3000);
      std::vector<float> out(4000);
      bool counted = true, fewest = true;
      std::size_t i = 0, step = 1;
      while (i < in.size()) {
        const std::size_t n = std::min(step, in.size() - i);
        const std::size_t expected = r.outputsFor(n);
        counted = counted && r.process(in.data() + i, n, out.data()) == expected;
        i += n;
        step = step * 7 % 131 + 1;
        for (std::size_t want = 1; want < 40; ++want) {
          const std::size_t need = r.inputsFor(want);
          fewest = fewest && r.outputsFor(need) >= want && (need == 0 || r.outputsFor(need - 1) < want);
        }
      }
      CHECK(counted);
      CHECK(fewest);
      CHECK(r.inputsFor(0) == 0);
    }
  }
  {  // silence: no work while nothing rings inside, and the ringing of a sound is kept
    const std::vector<float> in = sine(1000.0, 48000.0, 200);
    const std::vector<float> zeros(500, 0.0f);
    Resampler fed(147, 160), skipped(147, 160);
    CHECK(fed.quiet() && skipped.quiet());
    std::vector<float> a, b(1000, -1.0f);
    fed.process(in.data(), in.size(), a);
    fed.process(zeros.data(), zeros.size(), a);
    std::size_t n = skipped.process(in.data(), in.size(), b.data());
    CHECK(!skipped.quiet());
    n += skipped.processSilence(zeros.size(), b.data() + n);
    b.resize(n);
    CHECK(a == b);
    CHECK(skipped.quiet());  // by now only silence is left
    std::vector<float> more(600, -1.0f);
    const std::size_t m = skipped.processSilence(zeros.size(), more.data());
    bool silent = true;
    for (std::size_t k = 0; k < m; ++k) silent = silent && more[k] == 0.0f;
    CHECK(silent && m > 0);
  }
  {  // bad arguments are refused loudly
    bool threw = false;
    try { Resampler bad(0, 2); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
  }
}
