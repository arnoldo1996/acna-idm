#include "Core/IdmTypes.h"

#include "Core/Types.h"

namespace acna::idm {
namespace {

constexpr TrackDefault kDefaults[kTracks] = {
    // name       short  model root level  pan   send  tune harm  timbre morph decay lpg   gate  engine
    {"KICK",      "KCK", 13,  36,  0.62f, 0.00f, 0.06f, 0.0f, 0.50f, 0.50f, 0.50f, 0.42f, 0.55f, 0.55f, 2},
    {"SNARE",     "SNR", 14,  60,  0.85f, 0.04f, 0.18f, 0.0f, 0.50f, 0.55f, 0.50f, 0.35f, 0.60f, 0.45f, 2},
    {"HAT",       "HAT", 15,  72,  0.95f, 0.16f, 0.10f, 0.0f, 0.50f, 0.50f, 0.50f, 0.20f, 0.65f, 0.30f, 2},
    {"PERC",      "PRC", 12,  60,  0.75f, -0.20f, 0.28f, 0.0f, 0.50f, 0.60f, 0.45f, 0.30f, 0.55f, 0.50f, 2},
    {"BASS",      "BAS", 0,   36,  0.70f, 0.00f, 0.08f, 0.0f, 0.35f, 0.28f, 0.30f, 0.45f, 0.40f, 0.90f, 1},
    {"STAB",      "STB", 2,   48,  0.75f, 0.22f, 0.42f, 0.0f, 0.50f, 0.55f, 0.40f, 0.35f, 0.50f, 0.70f, 3},
    {"TEXTURE",   "TEX", 10,  60,  1.00f, -0.32f, 0.55f, 0.0f, 0.60f, 0.50f, 0.60f, 0.55f, 0.55f, 1.20f, 4},
    {"NOISE",     "NOI", 9,   60,  0.75f, 0.34f, 0.62f, 0.0f, 0.50f, 0.50f, 0.50f, 0.50f, 0.60f, 1.00f, 6},
};

// Minor, Dorian, Phrygian, Major, Pentatonic (minor).
constexpr int kScales[][7] = {
    {0, 2, 3, 5, 7, 8, 10},
    {0, 2, 3, 5, 7, 9, 10},
    {0, 1, 3, 5, 7, 8, 10},
    {0, 2, 4, 5, 7, 9, 11},
    {0, 3, 5, 7, 10, 0, 0},
};

constexpr int kScaleSizes[5] = {7, 7, 7, 7, 5};

}  // namespace

const TrackDefault& trackDefault(int track) {
  if (track < 0) {
    track = 0;
  } else if (track >= kTracks) {
    track = kTracks - 1;
  }
  return kDefaults[track];
}

const char* trackName(int track) { return trackDefault(track).name; }
const char* trackShortName(int track) { return trackDefault(track).shortName; }

const char* modelName(int model) { return modelInfo(model).name; }

int defaultModelForTrack(int track) { return trackDefault(track).model; }
int defaultEngineForTrack(int track) { return trackDefault(track).engine; }

const char* engineName(int engine) {
  switch (static_cast<EngineKind>(engine)) {
    case EngineKind::Plaits: return "PLAITS";
    case EngineKind::PhaseFm: return "PHASE FM";
    case EngineKind::AnalogDrums: return "ANALOG KIT";
    case EngineKind::Wavetable: return "WAVETABLE";
    case EngineKind::Granular: return "GRAINS";
    case EngineKind::Pluck: return "PLUCK";
    case EngineKind::Digital: return "DIGITAL";
    case EngineKind::Sampler: return "SAMPLER";
  }
  return "PLAITS";
}

const char* scaleName(int scale) {
  switch (static_cast<Scale>(scale)) {
    case Scale::Minor: return "MINOR";
    case Scale::Dorian: return "DORIAN";
    case Scale::Phrygian: return "PHRYGIAN";
    case Scale::Major: return "MAJOR";
    case Scale::Pentatonic: return "PENTA";
  }
  return "MINOR";
}

int scaleSize(int scale) {
  if (scale < 0 || scale >= 5) {
    return kScaleSizes[0];
  }
  return kScaleSizes[scale];
}

int scaleSemitone(int scale, int degree) {
  if (scale < 0 || scale >= 5) {
    scale = 0;
  }
  const int size = kScaleSizes[scale];
  int octave = degree / size;
  int index = degree % size;
  if (index < 0) {
    index += size;
    --octave;
  }
  return octave * 12 + kScales[scale][index];
}

const char* directionName(int direction) {
  switch (static_cast<Direction>(direction)) {
    case Direction::Forward: return "FWD";
    case Direction::Reverse: return "REV";
    case Direction::PingPong: return "PONG";
    case Direction::Random: return "RND";
  }
  return "FWD";
}

}  // namespace acna::idm



