#include "core/record_ring.h"

#include <algorithm>
#include <cmath>

namespace backhaul {

RecordRing::RecordRing() : data_(kCapacity) {}

void RecordRing::write(const float* samples, std::size_t count) {
  if (!enabled_.load(std::memory_order_acquire) || samples == nullptr || count == 0) return;
  const std::size_t w = write_.load(std::memory_order_relaxed);
  const std::size_t r = read_.load(std::memory_order_acquire);
  const std::size_t space = kCapacity - (w - r);
  const std::size_t take = std::min(count, space);
  if (take < count) dropped_.fetch_add(count - take, std::memory_order_relaxed);
  for (std::size_t i = 0; i < take; ++i) {
    // Scaled like the 16-bit sound it usually came from, so that sound which was 16-bit
    // stays exactly as it was.
    const long v = std::clamp(std::lrintf(samples[i] * 32768.0f), -32768L, 32767L);
    data_[(w + i) & (kCapacity - 1)] = static_cast<std::int16_t>(v);
  }
  write_.store(w + take, std::memory_order_release);
}

std::size_t RecordRing::read(std::int16_t* out, std::size_t max) {
  const std::size_t r = read_.load(std::memory_order_relaxed);
  const std::size_t have = write_.load(std::memory_order_acquire) - r;
  const std::size_t take = std::min(have, max);
  for (std::size_t i = 0; i < take; ++i) out[i] = data_[(r + i) & (kCapacity - 1)];
  read_.store(r + take, std::memory_order_release);
  return take;
}

void RecordRing::clear() {
  read_.store(write_.load(std::memory_order_acquire), std::memory_order_release);
  dropped_.store(0, std::memory_order_relaxed);
}

}  // namespace backhaul
