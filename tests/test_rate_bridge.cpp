#include <algorithm>
#include <cmath>
#include <numeric>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "check.h"
#include "core/rate_bridge.h"
#include "core/resampler.h"

using namespace backhaul;

namespace {
constexpr double kPi = 3.14159265358979323846;

// A 48 kHz source for the playing side: a sine on the channels in `mask`, counted on so
// that any way of asking for it gives one unbroken stream.
struct Source {
  int channels = 2;
  double freq = 1000.0;
  std::uint32_t mask = 1;
  std::uint64_t at = 0;      // frames handed out so far
  std::uint64_t until = 0;   // 0 = for ever; else silence from this frame on
  std::size_t calls = 0;
  void operator()(float* out, std::size_t frames) {
    ++calls;
    const std::size_t ch = static_cast<std::size_t>(channels);
    for (std::size_t i = 0; i < frames; ++i, ++at) {
      const bool sounding = until == 0 || at < until;
      const float v = sounding ? static_cast<float>(0.5 * std::sin(2.0 * kPi * freq * static_cast<double>(at) / 48000.0)) : 0.0f;
      for (std::size_t c = 0; c < ch; ++c) out[i * ch + c] = ((mask >> c) & 1u) != 0 ? v : 0.0f;
    }
  }
};

// Plays `seconds` through a bridge in blocks of `block` device frames (or changing sizes
// when block is 0) and returns the interleaved device-rate result.
std::vector<float> play(RateBridgeOut& bridge, Source& source, std::size_t totalFrames, std::size_t block) {
  const std::size_t ch = static_cast<std::size_t>(bridge.channels());
  std::vector<float> all(totalFrames * ch, -9.0f);
  std::size_t done = 0, step = 1;
  while (done < totalFrames) {
    std::size_t n = block > 0 ? block : step;
    n = std::min(n, totalFrames - done);
    bridge.fill(all.data() + done * ch, n, [&](float* o, std::size_t f) { source(o, f); });
    done += n;
    step = step * 5 % 509 + 1;
  }
  return all;
}

// Signal-to-error ratio in dB of channel `c` against the ideal sine at the device's rate,
// after the delay of the conversion; the start (while the filter fills) is skipped.
double snrOut(const std::vector<float>& all, int channels, int c, int rate, double freq, double delaySamples) {
  double sig = 0.0, err = 0.0;
  const std::size_t frames = all.size() / static_cast<std::size_t>(channels);
  for (std::size_t m = 400; m < frames; ++m) {
    const double ideal = 0.5 * std::sin(2.0 * kPi * freq * (static_cast<double>(m) - delaySamples) / rate);
    const double got = all[m * static_cast<std::size_t>(channels) + static_cast<std::size_t>(c)];
    sig += ideal * ideal;
    err += (got - ideal) * (got - ideal);
  }
  return 10.0 * std::log10(sig / err);
}

double delaySamplesOut(int rate) {
  const int g = std::gcd(rate, 48000);
  return Resampler(rate / g, 48000 / g).delayInOutputSamples();
}
}  // namespace

void testRateBridge() {
  {  // rates as the screen shows them, and which ones are taken
    CHECK(rateLabel(44100) == "44.1kHz");
    CHECK(rateLabel(48000) == "48kHz");
    CHECK(rateLabel(88200) == "88.2kHz");
    CHECK(rateLabel(96000) == "96kHz");
    CHECK(rateLabel(176400) == "176.4kHz");
    CHECK(rateLabel(47952) == "47.952kHz");
    CHECK(rateLabel(0).empty());
    CHECK(rateSupported(44100) && rateSupported(48000) && rateSupported(88200) && rateSupported(96000));
    CHECK(!rateSupported(32000) && !rateSupported(176400) && !rateSupported(192000) && !rateSupported(0));
    CHECK(deviceRateHz(96000.0) == 96000);
    CHECK(deviceRateHz(44099.9999) == 44100);
    CHECK(deviceRateHz(0.0) == 0 && deviceRateHz(-48000.0) == 0 && deviceRateHz(std::nan("")) == 0 && deviceRateHz(1e12) == 0);
  }
  {  // rates the bridge cannot work with are refused loudly
    bool threw = false;
    try { RateBridgeOut bad(192000, 2, 512); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { RateBridgeIn bad(176400, 2, 512); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { RateBridgeOut bad(96000, 0, 512); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
  }
  {  // 48 kHz passes straight through: the mixer writes into the device's block itself
    RateBridgeOut bridge(48000, 2, 256);
    CHECK(!bridge.converts() && bridge.delayMs() == 0.0);
    Source a, b;
    const std::vector<float> through = play(bridge, a, 1000, 256);
    std::vector<float> direct(2000);
    b(direct.data(), 1000);
    CHECK(through == direct);
    CHECK(a.at == 1000);
  }

  for (const int rate : {44100, 88200, 96000}) {
    {  // a tone keeps its pitch, comes through clean, with the delay of the table (< 0.4 ms)
      RateBridgeOut bridge(rate, 2, 512);
      CHECK(bridge.converts());
      CHECK(bridge.delayMs() > 0.3 && bridge.delayMs() < 0.34);
      Source source;
      source.freq = 1000.0;
      const std::vector<float> all = play(bridge, source, static_cast<std::size_t>(rate) / 2, 512);
      CHECK(snrOut(all, 2, 0, rate, 1000.0, delaySamplesOut(rate)) > 60.0);
      source = Source{};
      source.freq = 7000.0;
      RateBridgeOut again(rate, 2, 512);
      const std::vector<float> high = play(again, source, static_cast<std::size_t>(rate) / 2, 512);
      CHECK(snrOut(high, 2, 0, rate, 7000.0, delaySamplesOut(rate)) > 60.0);
    }
    {  // over a long run the 48 kHz taken matches the device's rate exactly: nothing piles up
      RateBridgeOut bridge(rate, 1, 480);
      Source source;
      source.channels = 1;
      const std::size_t blocks = 20 * static_cast<std::size_t>(rate) / 480;  // 20 seconds
      std::vector<float> block(480);
      for (std::size_t i = 0; i < blocks; ++i) bridge.fill(block.data(), 480, [&](float* o, std::size_t f) { source(o, f); });
      const double expected = static_cast<double>(blocks) * 480.0 * 48000.0 / rate;
      CHECK(std::fabs(static_cast<double>(source.at) - expected) < 3.0);
    }
    {  // the block sizes the device asks for do not change the sound, down to single frames
      RateBridgeOut fixed(rate, 3, 1024), changing(rate, 3, 1024);
      Source a, b;
      a.channels = b.channels = 3;
      a.mask = b.mask = 0b101u;
      const std::vector<float> one = play(fixed, a, 20000, 512);
      const std::vector<float> two = play(changing, b, 20000, 0);
      CHECK(one == two);
      CHECK(a.at == b.at);
    }
    {  // a block bigger than announced is done in parts, with the same result
      RateBridgeOut small(rate, 1, 64), big(rate, 1, 4096);
      Source a, b;
      a.channels = b.channels = 1;
      CHECK(play(small, a, 9000, 1000) == play(big, b, 9000, 1000));
    }
    {  // the 48 kHz asked for stays within what the bridge holds, whatever the block size
      bool within = true;
      for (std::size_t maxFrames : {std::size_t{1}, std::size_t{2}, std::size_t{7}, std::size_t{64}, std::size_t{441}, std::size_t{2048}}) {
        RateBridgeOut bridge(rate, 1, maxFrames);
        Source source;
        source.channels = 1;
        std::vector<float> out(maxFrames);
        std::size_t step = 1;
        for (int i = 0; i < 3000; ++i) {
          const std::size_t n = std::min(maxFrames, step);
          const std::size_t need = bridge.mixerFramesFor(n);
          within = within && need <= n * 48000 / static_cast<std::size_t>(rate) + 2;
          bridge.fill(out.data(), n, [&](float* o, std::size_t f) { source(o, f); });
          step = step * 3 % 2053 + 1;
        }
      }
      CHECK(within);
    }
    {  // silent channels and the end of a sound: exactly what a converter fed everything gives
      // (a silent channel is not filtered, but its filter's ringing is never cut short)
      RateBridgeOut bridge(rate, 2, 300);
      Source source;
      source.mask = 0b01u;
      source.until = 4000;  // channel 1 sounds, then stops; channel 2 is silent all along
      const std::vector<float> all = play(bridge, source, 12000, 0);
      Source ref;
      ref.channels = 1;
      ref.until = 4000;
      std::vector<float> in(static_cast<std::size_t>(source.at)), expected;
      ref(in.data(), in.size());
      const int g = std::gcd(rate, 48000);
      Resampler direct(rate / g, 48000 / g);
      direct.process(in.data(), in.size(), expected);
      bool same = true, silent = true;
      for (std::size_t m = 0; m < 12000; ++m) {
        same = same && all[m * 2] == expected[m];
        silent = silent && all[m * 2 + 1] == 0.0f;
      }
      CHECK(same);
      CHECK(silent);
      CHECK(all[(4000 * static_cast<std::size_t>(rate) / 48000 + 200) * 2] == 0.0f);  // after the end: silence again
    }
  }

  {  // the delays of the design's table (milliseconds)
    CHECK_NEAR(RateBridgeOut(44100, 1, 64).delayMs(), 0.333, 0.005);
    CHECK_NEAR(RateBridgeOut(88200, 1, 64).delayMs(), 0.333, 0.005);
    CHECK_NEAR(RateBridgeOut(96000, 1, 64).delayMs(), 0.328, 0.005);
    CHECK_NEAR(RateBridgeIn(44100, 2, 64).delayMs(), 0.363, 0.005);
    CHECK_NEAR(RateBridgeIn(88200, 2, 64).delayMs(), 0.181, 0.005);
    CHECK_NEAR(RateBridgeIn(96000, 2, 64).delayMs(), 0.161, 0.005);
    CHECK(RateBridgeIn(48000, 2, 64).delayMs() == 0.0);
  }

  for (const int rate : {44100, 88200, 96000}) {
    // The recording side: the chosen pair comes out at 48 kHz in its place, the rest silent.
    const std::size_t ch = 4, block = 256;
    RateBridgeIn bridge(rate, static_cast<int>(ch), block);
    CHECK(bridge.converts());
    std::vector<float> in(block * ch), out(bridge.maxOutputFrames() * ch), left, right;
    bool othersSilent = true;
    std::uint64_t at = 0;
    std::size_t total = 0, inTotal = 0;
    for (int b = 0; b < 400; ++b) {
      for (std::size_t i = 0; i < block; ++i, ++at) {
        const double t = static_cast<double>(at) / rate;
        in[i * ch + 0] = 0.9f;  // not chosen
        in[i * ch + 1] = 0.9f;
        in[i * ch + 2] = static_cast<float>(0.5 * std::sin(2.0 * kPi * 1000.0 * t));
        in[i * ch + 3] = static_cast<float>(0.25 * std::sin(2.0 * kPi * 1000.0 * t));
      }
      const std::size_t n = bridge.convert(in.data(), block, 2, out.data());
      CHECK(n <= bridge.maxOutputFrames());
      for (std::size_t i = 0; i < n; ++i) {
        othersSilent = othersSilent && out[i * ch] == 0.0f && out[i * ch + 1] == 0.0f;
        left.push_back(out[i * ch + 2]);
        right.push_back(out[i * ch + 3]);
      }
      total += n;
      inTotal += block;
    }
    CHECK(othersSilent);
    // As much 48 kHz as the device's rate says (to within a sample).
    CHECK(std::fabs(static_cast<double>(total) - static_cast<double>(inTotal) * 48000.0 / rate) < 2.0);
    // The tone keeps its pitch and its level on each side.
    const int g = std::gcd(48000, rate);
    const double delay = Resampler(48000 / g, rate / g).delayInOutputSamples();
    double sig = 0.0, err = 0.0, sigR = 0.0, errR = 0.0;
    for (std::size_t m = 400; m < left.size(); ++m) {
      const double ideal = std::sin(2.0 * kPi * 1000.0 * (static_cast<double>(m) - delay) / 48000.0);
      sig += 0.25 * ideal * ideal;
      err += (left[m] - 0.5 * ideal) * (left[m] - 0.5 * ideal);
      sigR += 0.0625 * ideal * ideal;
      errR += (right[m] - 0.25 * ideal) * (right[m] - 0.25 * ideal);
    }
    CHECK(10.0 * std::log10(sig / err) > 60.0);
    CHECK(10.0 * std::log10(sigR / errR) > 60.0);

    // Another pair: starts afresh, so the first block matches a new bridge's first block.
    RateBridgeIn fresh(rate, static_cast<int>(ch), block);
    std::vector<float> a(bridge.maxOutputFrames() * ch), c(bridge.maxOutputFrames() * ch);
    const std::size_t na = bridge.convert(in.data(), block, 0, a.data());
    const std::size_t nc = fresh.convert(in.data(), block, 0, c.data());
    CHECK(na == nc && a == c);
    // The last channel alone (a device with an odd number of inputs): only it is filled.
    const std::size_t nl = bridge.convert(in.data(), block, 3, a.data());
    bool onlyLast = nl > 0;
    for (std::size_t i = 0; i < nl; ++i) onlyLast = onlyLast && a[i * ch] == 0.0f && a[i * ch + 1] == 0.0f && a[i * ch + 2] == 0.0f;
    CHECK(onlyLast);
    // Not a channel of the device: nothing.
    CHECK(bridge.convert(in.data(), block, 4, a.data()) == 0);
    CHECK(bridge.convert(in.data(), block, -1, a.data()) == 0);
  }
  {  // at 48 kHz the recording side hands over the chosen pair untouched
    RateBridgeIn bridge(48000, 3, 8);
    CHECK(!bridge.converts() && bridge.maxOutputFrames() == 8);
    std::vector<float> in(24), out(24, -1.0f);
    for (std::size_t i = 0; i < in.size(); ++i) in[i] = static_cast<float>(i) / 32.0f;
    CHECK(bridge.convert(in.data(), 8, 1, out.data()) == 8);
    bool ok = true;
    for (std::size_t i = 0; i < 8; ++i) ok = ok && out[i * 3] == 0.0f && out[i * 3 + 1] == in[i * 3 + 1] && out[i * 3 + 2] == in[i * 3 + 2];
    CHECK(ok);
  }
}
