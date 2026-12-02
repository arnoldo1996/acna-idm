#include "Core/Pattern.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "Core/IdmTypes.h"
#include "Core/Rng.h"

namespace acna::idm {
namespace {

float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

void setStep(Step& s, bool on, float velocity, float probability, int ratchet,
             int note, float gate, float lock = -1.0f) {
  s.on.store(on, std::memory_order_relaxed);
  s.velocity.store(clamp01(velocity), std::memory_order_relaxed);
  s.probability.store(clamp01(probability), std::memory_order_relaxed);
  s.ratchet.store(std::max(1, std::min(4, ratchet)), std::memory_order_relaxed);
  s.note.store(std::max(-24, std::min(24, note)), std::memory_order_relaxed);
  s.gate.store(std::max(0.1f, std::min(4.0f, gate)), std::memory_order_relaxed);
  s.lock.store(lock, std::memory_order_relaxed);
}

// Bjorklund-style even distribution.
void euclidean(int steps, int pulses, int rotation, bool* out) {
  for (int i = 0; i < steps; ++i) {
    out[i] = false;
  }
  if (pulses <= 0 || steps <= 0) {
    return;
  }
  pulses = std::min(pulses, steps);
  int bucket = 0;
  for (int i = 0; i < steps; ++i) {
    bucket += pulses;
    if (bucket >= steps) {
      bucket -= steps;
      out[(i + rotation + steps * 4) % steps] = true;
    }
  }
}

int scaleInterval(int scale, int index) {
  const int size = scaleSize(scale);
  return scaleSemitone(scale, index % size);
}

void writeU8(std::vector<uint8_t>& out, uint8_t v) { out.push_back(v); }

void writeU16(std::vector<uint8_t>& out, uint16_t v) {
  out.push_back(static_cast<uint8_t>(v & 0xff));
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xff));
}

void writeI32(std::vector<uint8_t>& out, int32_t v) {
  const auto* bytes = reinterpret_cast<const uint8_t*>(&v);
  out.insert(out.end(), bytes, bytes + sizeof(v));
}

void writeF32(std::vector<uint8_t>& out, float v) {
  const auto* bytes = reinterpret_cast<const uint8_t*>(&v);
  out.insert(out.end(), bytes, bytes + sizeof(v));
}

bool readU8(const uint8_t* data, std::size_t size, std::size_t& pos, uint8_t& v) {
  if (pos + 1 > size) return false;
  v = data[pos++];
  return true;
}

bool readU16(const uint8_t* data, std::size_t size, std::size_t& pos, uint16_t& v) {
  if (pos + 2 > size) return false;
  v = static_cast<uint16_t>(data[pos]) |
      static_cast<uint16_t>(static_cast<uint16_t>(data[pos + 1]) << 8);
  pos += 2;
  return true;
}

bool readI32(const uint8_t* data, std::size_t size, std::size_t& pos, int32_t& v) {
  if (pos + 4 > size) return false;
  std::memcpy(&v, data + pos, 4);
  pos += 4;
  return true;
}

bool readF32(const uint8_t* data, std::size_t size, std::size_t& pos, float& v) {
  if (pos + 4 > size) return false;
  std::memcpy(&v, data + pos, 4);
  pos += 4;
  return true;
}

}  // namespace

void Step::reset() {
  on.store(false, std::memory_order_relaxed);
  velocity.store(0.8f, std::memory_order_relaxed);
  probability.store(1.0f, std::memory_order_relaxed);
  ratchet.store(1, std::memory_order_relaxed);
  note.store(0, std::memory_order_relaxed);
  gate.store(1.0f, std::memory_order_relaxed);
  lock.store(-1.0f, std::memory_order_relaxed);
  slice.store(0, std::memory_order_relaxed);
}

void Pattern::clear() {
  for (int t = 0; t < kTracks; ++t) {
    for (int s = 0; s < kSteps; ++s) {
      steps[t][s].reset();
    }
  }
  length.store(16, std::memory_order_relaxed);
}

PatternStore::PatternStore() { initDemo(); }

Pattern& PatternStore::pattern(int index) {
  index = std::max(0, std::min(kPatterns - 1, index));
  return patterns_[index];
}

const Pattern& PatternStore::pattern(int index) const {
  index = std::max(0, std::min(kPatterns - 1, index));
  return patterns_[index];
}

Step& PatternStore::step(int pattern, int track, int index) {
  return patterns_[std::max(0, std::min(kPatterns - 1, pattern))]
      .steps[std::max(0, std::min(kTracks - 1, track))]
             [std::max(0, std::min(kSteps - 1, index))];
}

const Step& PatternStore::step(int pattern, int track, int index) const {
  return patterns_[std::max(0, std::min(kPatterns - 1, pattern))]
      .steps[std::max(0, std::min(kTracks - 1, track))]
             [std::max(0, std::min(kSteps - 1, index))];
}

int PatternStore::length(int pattern) const {
  return std::max(1, std::min(kSteps, this->pattern(pattern).length.load(
                                          std::memory_order_relaxed)));
}

void PatternStore::setLength(int pattern, int length) {
  this->pattern(pattern).length.store(std::max(1, std::min(kSteps, length)),
                                      std::memory_order_relaxed);
}

void PatternStore::clearPattern(int pattern) { this->pattern(pattern).clear(); }

void PatternStore::copyPattern(int from, int to) {
  auto& src = this->pattern(from);
  auto& dst = this->pattern(to);
  dst.length.store(src.length.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
  for (int t = 0; t < kTracks; ++t) {
    for (int s = 0; s < kSteps; ++s) {
      const auto& a = src.steps[t][s];
      auto& b = dst.steps[t][s];
      b.on.store(a.on.load(std::memory_order_relaxed), std::memory_order_relaxed);
      b.velocity.store(a.velocity.load(std::memory_order_relaxed),
                       std::memory_order_relaxed);
      b.probability.store(a.probability.load(std::memory_order_relaxed),
                          std::memory_order_relaxed);
      b.ratchet.store(a.ratchet.load(std::memory_order_relaxed),
                      std::memory_order_relaxed);
      b.note.store(a.note.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
      b.gate.store(a.gate.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
      b.lock.store(a.lock.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
      b.slice.store(a.slice.load(std::memory_order_relaxed),
                    std::memory_order_relaxed);
    }
  }
}

void PatternStore::copyFrom(const PatternStore& other) {
  for (int p = 0; p < kPatterns; ++p) {
    patterns_[p].length.store(other.length(p), std::memory_order_relaxed);
    for (int t = 0; t < kTracks; ++t) {
      for (int s = 0; s < kSteps; ++s) {
        const auto& a = other.step(p, t, s);
        auto& b = patterns_[p].steps[t][s];
        b.on.store(a.on.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
        b.velocity.store(a.velocity.load(std::memory_order_relaxed),
                         std::memory_order_relaxed);
        b.probability.store(a.probability.load(std::memory_order_relaxed),
                            std::memory_order_relaxed);
        b.ratchet.store(a.ratchet.load(std::memory_order_relaxed),
                        std::memory_order_relaxed);
        b.note.store(a.note.load(std::memory_order_relaxed),
                     std::memory_order_relaxed);
        b.gate.store(a.gate.load(std::memory_order_relaxed),
                     std::memory_order_relaxed);
        b.lock.store(a.lock.load(std::memory_order_relaxed),
                     std::memory_order_relaxed);
        b.slice.store(a.slice.load(std::memory_order_relaxed),
                      std::memory_order_relaxed);
      }
    }
  }
}

void PatternStore::generate(int patternIndex, uint32_t seed, float density,
                            int scale) {
  auto& p = pattern(patternIndex);
  p.clear();
  density = clamp01(density);
  Rng rng(seed ^ (static_cast<uint32_t>(patternIndex + 1) * 0x9e3779b9u));

  bool grid[kSteps];

  // ---- kick -------------------------------------------------------------
  const int kickPulses =
      std::max(3, std::min(6, 4 + (density > 0.62f ? 1 : 0) + (rng.chance(0.3f) ? 1 : 0)));
  euclidean(16, kickPulses, rng.rangeInt(0, 3), grid);
  for (int s = 0; s < 16; ++s) {
    if (!grid[s]) {
      continue;
    }
    const float accent = (s % 4 == 0) ? 1.0f : rng.range(0.62f, 0.82f);
    setStep(p.steps[0][s], true, accent, 1.0f,
            rng.chance(0.12f) ? 2 : 1, 0, 0.55f);
  }
  if (rng.chance(0.45f + density * 0.3f)) {
    const int ghost = rng.rangeInt(0, 15);
    setStep(p.steps[0][ghost], true, rng.range(0.25f, 0.45f), 0.35f, 1, 0, 0.35f);
  }

  // ---- snare ------------------------------------------------------------
  for (int s : {4, 12}) {
    setStep(p.steps[1][s], true, rng.range(0.75f, 0.9f), 1.0f,
            rng.chance(0.08f) ? 2 : 1, 0, 0.45f);
  }
  if (rng.chance(0.7f)) {
    setStep(p.steps[1][7], true, rng.range(0.3f, 0.5f), 0.28f, 1, 0, 0.3f);
  }
  if (rng.chance(0.55f)) {
    setStep(p.steps[1][15], true, rng.range(0.35f, 0.55f), 0.35f,
            rng.chance(0.25f) ? 2 : 1, 0, 0.3f);
  }

  // ---- hats -------------------------------------------------------------
  euclidean(16, 8, 0, grid);
  for (int s = 0; s < 16; ++s) {
    if (!grid[s]) {
      continue;
    }
    const bool offbeat = (s % 4 != 0);
    setStep(p.steps[2][s], true, offbeat ? rng.range(0.32f, 0.5f) : 0.62f, 1.0f,
            rng.chance(0.18f) ? 2 : 1, 0, 0.4f);
  }
  for (int s = 1; s < 16; s += 2) {
    if (!p.steps[2][s].on.load()) {
      setStep(p.steps[2][s], true, rng.range(0.22f, 0.42f), rng.range(0.25f, 0.5f),
              1, 0, 0.3f);
    }
  }

  // ---- percussion -------------------------------------------------------
  const int percPulses =
      std::max(2, std::min(7, 2 + static_cast<int>(density * 4.0f) + rng.rangeInt(0, 2)));
  euclidean(16, percPulses, rng.rangeInt(0, 15), grid);
  for (int s = 0; s < 16; ++s) {
    if (!grid[s]) {
      continue;
    }
    const int degree = rng.rangeInt(0, 6);
    setStep(p.steps[3][s], true, rng.range(0.4f, 0.75f),
            rng.range(0.35f, 0.8f), rng.rangeInt(1, 3),
            scaleSemitone(scale, degree), 0.6f, rng.chance(0.25f) ? rng.nextFloat() : -1.0f);
  }

  // ---- bass -------------------------------------------------------------
  const int motif[6] = {0, 3, 6, 8, 11, 14};
  const int degrees[6] = {0, 0, 4, 2, 5, 1};
  for (int i = 0; i < 6; ++i) {
    if (!rng.chance(0.72f + density * 0.25f) && i != 0) {
      continue;
    }
    const int stepIndex = motif[i];
    const int degree = degrees[i] + (rng.chance(0.3f) ? rng.rangeInt(-1, 2) : 0);
    setStep(p.steps[4][stepIndex], true, i == 0 ? 1.0f : rng.range(0.62f, 0.9f),
            0.94f, rng.chance(0.1f) ? 2 : 1, scaleSemitone(scale, degree), 0.95f);
  }
  if (rng.chance(0.5f)) {
    const int s = rng.rangeInt(0, 15);
    setStep(p.steps[4][s], true, rng.range(0.3f, 0.55f), 0.3f, 1,
            scaleSemitone(scale, rng.rangeInt(0, 6)), 0.5f);
  }

  // ---- stab -------------------------------------------------------------
  for (int s : {2, 7, 10, 15}) {
    if (!rng.chance(0.55f + density * 0.25f)) {
      continue;
    }
    setStep(p.steps[5][s], true, rng.range(0.42f, 0.7f),
            rng.range(0.45f, 0.75f), 1, scaleSemitone(scale, rng.rangeInt(0, 6)),
            0.85f, rng.chance(0.35f) ? rng.nextFloat() : -1.0f);
  }

  // ---- texture / noise --------------------------------------------------
  const int textureHits = 1 + (density > 0.5f ? 1 : 0) + (rng.chance(0.35f) ? 1 : 0);
  for (int i = 0; i < textureHits; ++i) {
    const int s = rng.rangeInt(0, 15);
    setStep(p.steps[6][s], true, rng.range(0.22f, 0.5f), rng.range(0.2f, 0.55f),
            1, scaleSemitone(scale, rng.rangeInt(0, 12)), 1.6f,
            rng.nextFloat());
    p.steps[6][s].slice.store(rng.rangeInt(0, 7), std::memory_order_relaxed);
  }
  const int noiseHits = 1 + (rng.chance(0.5f) ? 1 : 0);
  for (int i = 0; i < noiseHits; ++i) {
    const int s = rng.rangeInt(0, 15);
    setStep(p.steps[7][s], true, rng.range(0.18f, 0.4f), rng.range(0.15f, 0.4f),
            rng.rangeInt(1, 2), rng.rangeInt(-5, 7), 0.8f);
    p.steps[7][s].slice.store(rng.rangeInt(0, 7), std::memory_order_relaxed);
  }
}

void PatternStore::mutate(int patternIndex, uint32_t seed, float amount, int scale) {
  auto& p = pattern(patternIndex);
  amount = clamp01(amount);
  Rng rng(seed);
  const int operations = 4 + static_cast<int>(amount * 54.0f);

  for (int i = 0; i < operations; ++i) {
    const int track = rng.chance(0.62f) ? rng.rangeInt(0, 3) : rng.rangeInt(0, 5);
    const int s = rng.rangeInt(0, 15);
    auto& st = p.steps[track][s];
    const bool on = st.on.load(std::memory_order_relaxed);

    switch (rng.rangeInt(0, 7)) {
      case 0:
        st.on.store(!on, std::memory_order_relaxed);
        if (!on) {
          st.velocity.store(rng.range(0.4f, 0.95f), std::memory_order_relaxed);
          st.probability.store(rng.range(0.55f, 1.0f), std::memory_order_relaxed);
          st.note.store(track >= 3 ? scaleSemitone(scale, rng.rangeInt(0, 7)) : 0,
                        std::memory_order_relaxed);
          st.slice.store(track >= 6 ? rng.rangeInt(0, 7) : 0,
                         std::memory_order_relaxed);
        }
        break;
      case 1:
        st.probability.store(clamp01(st.probability.load(std::memory_order_relaxed) +
                                     rng.range(-0.3f, 0.3f)),
                             std::memory_order_relaxed);
        break;
      case 2:
        st.ratchet.store(rng.rangeInt(1, 4), std::memory_order_relaxed);
        break;
      case 3: {
        int note = st.note.load(std::memory_order_relaxed);
        const int dir = rng.chance(0.5f) ? 1 : -1;
        note += dir * std::abs(scaleInterval(scale, rng.rangeInt(1, 5)));
        st.note.store(std::max(-24, std::min(24, note)), std::memory_order_relaxed);
        break;
      }
      case 4:
        st.velocity.store(clamp01(st.velocity.load(std::memory_order_relaxed) +
                                  rng.range(-0.25f, 0.2f)),
                          std::memory_order_relaxed);
        break;
      case 5:
        st.gate.store(std::max(0.15f, std::min(3.0f,
                                    st.gate.load(std::memory_order_relaxed) +
                                        rng.range(-0.35f, 0.5f))),
                      std::memory_order_relaxed);
        break;
      case 6:
        st.lock.store(st.lock.load(std::memory_order_relaxed) < 0.0f
                          ? rng.range(0.08f, 0.92f)
                          : -1.0f,
                      std::memory_order_relaxed);
        break;
      case 7:
        if (on) {
          st.velocity.store(std::min(1.0f,
                                     st.velocity.load(std::memory_order_relaxed) + 0.12f),
                            std::memory_order_relaxed);
        }
        break;
    }
  }

  // Never let the mutation silence the spine of the groove entirely.
  int kickCount = 0;
  for (int s = 0; s < 16; ++s) {
    kickCount += p.steps[0][s].on.load(std::memory_order_relaxed) ? 1 : 0;
  }
  if (kickCount < 2) {
    setStep(p.steps[0][0], true, 1.0f, 1.0f, 1, 0, 0.55f);
    setStep(p.steps[0][8], true, 0.8f, 1.0f, 1, 0, 0.55f);
  }
  int bassCount = 0;
  for (int s = 0; s < 16; ++s) {
    bassCount += p.steps[4][s].on.load(std::memory_order_relaxed) ? 1 : 0;
  }
  if (bassCount < 1) {
    setStep(p.steps[4][0], true, 0.9f, 0.9f, 1, 0, 0.9f);
  }
}

void PatternStore::initDemo() {
  constexpr uint32_t kSeed = 0x1d3a5d7u;
  generate(0, kSeed, 0.55f, static_cast<int>(Scale::Minor));
  generate(1, kSeed ^ 0x51ed270bu, 0.72f, static_cast<int>(Scale::Dorian));
  generate(2, kSeed ^ 0x2b7e1516u, 0.38f, static_cast<int>(Scale::Phrygian));
  generate(3, kSeed ^ 0x7f4a7c15u, 0.84f, static_cast<int>(Scale::Pentatonic));
}

std::vector<uint8_t> PatternStore::serialise() const {
  std::vector<uint8_t> out;
  out.reserve(4 + 2 + kPatterns * (4 + kTracks * kSteps * 20));
  writeU8(out, 'I');
  writeU8(out, 'D');
  writeU8(out, 'M');
  writeU8(out, '1');
  writeU16(out, 2);

  for (int p = 0; p < kPatterns; ++p) {
    const auto& pat = patterns_[p];
    writeI32(out, pat.length.load(std::memory_order_relaxed));
    for (int t = 0; t < kTracks; ++t) {
      for (int s = 0; s < kSteps; ++s) {
        const auto& st = pat.steps[t][s];
        writeU8(out, st.on.load(std::memory_order_relaxed) ? 1 : 0);
        writeF32(out, st.velocity.load(std::memory_order_relaxed));
        writeF32(out, st.probability.load(std::memory_order_relaxed));
        writeU8(out, static_cast<uint8_t>(
                         std::max(1, std::min(4, st.ratchet.load(std::memory_order_relaxed)))));
        writeU16(out, static_cast<uint16_t>(
                          static_cast<int16_t>(st.note.load(std::memory_order_relaxed))));
        writeF32(out, st.gate.load(std::memory_order_relaxed));
        writeF32(out, st.lock.load(std::memory_order_relaxed));
        writeU8(out, static_cast<uint8_t>(
                         std::max(0, std::min(63,
                             st.slice.load(std::memory_order_relaxed)))));
      }
    }
  }
  return out;
}

bool PatternStore::deserialise(const void* data, std::size_t size) {
  if (data == nullptr || size < 8) {
    return false;
  }
  const auto* bytes = static_cast<const uint8_t*>(data);
  std::size_t pos = 0;
  uint8_t m0, m1, m2, m3;
  uint16_t version = 0;
  if (!readU8(bytes, size, pos, m0) || !readU8(bytes, size, pos, m1) ||
      !readU8(bytes, size, pos, m2) || !readU8(bytes, size, pos, m3) ||
      !readU16(bytes, size, pos, version)) {
    return false;
  }
  if (m0 != 'I' || m1 != 'D' || m2 != 'M' || m3 != '1' ||
      (version != 1 && version != 2)) {
    return false;
  }

  // Read into a temporary store first so a truncated blob cannot leave the
  // live grid half-updated.
  for (int p = 0; p < kPatterns; ++p) {
    int32_t len = 16;
    if (!readI32(bytes, size, pos, len)) {
      return false;
    }
    patterns_[p].length.store(std::max(1, std::min(kSteps, static_cast<int>(len))),
                              std::memory_order_relaxed);
    for (int t = 0; t < kTracks; ++t) {
      for (int s = 0; s < kSteps; ++s) {
        uint8_t on = 0, ratchet = 1;
        uint16_t note = 0;
        uint8_t slice = 0;
        float velocity = 0.8f, probability = 1.0f, gate = 1.0f, lock = -1.0f;
        if (!readU8(bytes, size, pos, on) || !readF32(bytes, size, pos, velocity) ||
            !readF32(bytes, size, pos, probability) ||
            !readU8(bytes, size, pos, ratchet) ||
            !readU16(bytes, size, pos, note) ||
            !readF32(bytes, size, pos, gate) || !readF32(bytes, size, pos, lock)) {
          return false;
        }
        if (version >= 2 && !readU8(bytes, size, pos, slice)) {
          return false;
        }
        setStep(patterns_[p].steps[t][s], on != 0, velocity, probability,
                static_cast<int>(ratchet), static_cast<int16_t>(note), gate, lock);
        patterns_[p].steps[t][s].slice.store(slice, std::memory_order_relaxed);
      }
    }
  }
  return true;
}

std::vector<uint8_t> PatternStore::serialisePattern(int patternIndex) const {
  const int p = std::max(0, std::min(kPatterns - 1, patternIndex));
  const auto& pat = patterns_[p];
  std::vector<uint8_t> out;
  out.reserve(4 + 2 + 4 + kTracks * kSteps * 20);
  writeU8(out, 'I');
  writeU8(out, 'D');
  writeU8(out, 'M');
  writeU8(out, 'P');
  writeU16(out, 1);
  writeI32(out, pat.length.load(std::memory_order_relaxed));
  for (int t = 0; t < kTracks; ++t) {
    for (int s = 0; s < kSteps; ++s) {
      const auto& st = pat.steps[t][s];
      writeU8(out, st.on.load(std::memory_order_relaxed) ? 1 : 0);
      writeF32(out, st.velocity.load(std::memory_order_relaxed));
      writeF32(out, st.probability.load(std::memory_order_relaxed));
      writeU8(out, static_cast<uint8_t>(
                       std::max(1, std::min(4, st.ratchet.load(
                                                   std::memory_order_relaxed)))));
      writeU16(out, static_cast<uint16_t>(static_cast<int16_t>(
                       st.note.load(std::memory_order_relaxed))));
      writeF32(out, st.gate.load(std::memory_order_relaxed));
      writeF32(out, st.lock.load(std::memory_order_relaxed));
      writeU8(out, static_cast<uint8_t>(
                       std::max(0, std::min(63, st.slice.load(
                                                   std::memory_order_relaxed)))));
    }
  }
  return out;
}

bool PatternStore::deserialisePattern(const void* data, std::size_t size,
                                      int patternIndex) {
  if (data == nullptr || size < 10) {
    return false;
  }
  const auto* bytes = static_cast<const uint8_t*>(data);
  std::size_t pos = 0;
  uint8_t m0 = 0, m1 = 0, m2 = 0, m3 = 0;
  uint16_t version = 0;
  if (!readU8(bytes, size, pos, m0) || !readU8(bytes, size, pos, m1) ||
      !readU8(bytes, size, pos, m2) || !readU8(bytes, size, pos, m3) ||
      !readU16(bytes, size, pos, version)) {
    return false;
  }
  if (m0 != 'I' || m1 != 'D' || m2 != 'M' || m3 != 'P' || version != 1) {
    return false;
  }
  int32_t len = 16;
  if (!readI32(bytes, size, pos, len)) {
    return false;
  }

  Pattern temp;
  temp.length.store(std::max(1, std::min(kSteps, static_cast<int>(len))),
                    std::memory_order_relaxed);
  for (int t = 0; t < kTracks; ++t) {
    for (int s = 0; s < kSteps; ++s) {
      uint8_t on = 0, ratchet = 1, slice = 0;
      uint16_t note = 0;
      float velocity = 0.8f, probability = 1.0f, gate = 1.0f, lock = -1.0f;
      if (!readU8(bytes, size, pos, on) ||
          !readF32(bytes, size, pos, velocity) ||
          !readF32(bytes, size, pos, probability) ||
          !readU8(bytes, size, pos, ratchet) ||
          !readU16(bytes, size, pos, note) ||
          !readF32(bytes, size, pos, gate) ||
          !readF32(bytes, size, pos, lock) ||
          !readU8(bytes, size, pos, slice)) {
        return false;
      }
      setStep(temp.steps[t][s], on != 0, velocity, probability,
              static_cast<int>(ratchet), static_cast<int16_t>(note), gate,
              lock);
      temp.steps[t][s].slice.store(slice, std::memory_order_relaxed);
    }
  }

  const int target = std::max(0, std::min(kPatterns - 1, patternIndex));
  auto& dst = patterns_[target];
  dst.length.store(temp.length.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
  for (int t = 0; t < kTracks; ++t) {
    for (int s = 0; s < kSteps; ++s) {
      const auto& a = temp.steps[t][s];
      auto& b = dst.steps[t][s];
      b.on.store(a.on.load(std::memory_order_relaxed),
                 std::memory_order_relaxed);
      b.velocity.store(a.velocity.load(std::memory_order_relaxed),
                       std::memory_order_relaxed);
      b.probability.store(a.probability.load(std::memory_order_relaxed),
                          std::memory_order_relaxed);
      b.ratchet.store(a.ratchet.load(std::memory_order_relaxed),
                      std::memory_order_relaxed);
      b.note.store(a.note.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
      b.gate.store(a.gate.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
      b.lock.store(a.lock.load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
      b.slice.store(a.slice.load(std::memory_order_relaxed),
                    std::memory_order_relaxed);
    }
  }
  return true;
}

}  // namespace acna::idm


