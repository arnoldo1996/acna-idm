#pragma once

#include <cstdint>

namespace acna::idm {

constexpr int kTracks = 8;
constexpr int kSteps = 32;
constexpr int kPatterns = 4;

enum class TrackKind : int {
  Kick = 0,
  Snare,
  Hat,
  Perc,
  Bass,
  Stab,
  Texture,
  Noise,
};

// Sound engines available per track. Plaits is the original ACNA voice; the
// rest are independent implementations aimed at the classic IDM palette.
enum class EngineKind : int {
  Plaits = 0,
  PhaseFm,
  AnalogDrums,
  Wavetable,
  Granular,
  Pluck,
  Digital,
  Sampler,
};

constexpr int kEngineCount = 8;

const char* engineName(int engine);
int defaultEngineForTrack(int track);

// Voice model indices are product indices into acna::modelInfo() (see
// Core/ModelCatalog.cpp), not raw Plaits engine slots.
struct TrackDefault {
  const char* name;
  const char* shortName;
  int model;
  int rootNote;
  float level;
  float pan;
  float send;
  float tune;
  float harmonics;
  float timbre;
  float morph;
  float decay;
  float lpg;
  float gate;
  int engine;
};

const TrackDefault& trackDefault(int track);
const char* trackName(int track);
const char* trackShortName(int track);
const char* modelName(int model);
int defaultModelForTrack(int track);

enum class Scale : int {
  Minor = 0,
  Dorian,
  Phrygian,
  Major,
  Pentatonic,
};

const char* scaleName(int scale);
int scaleSize(int scale);
// Maps a (possibly negative or > size) scale degree onto semitones, wrapping
// octaves. Degree 0 is the root, degree `size` is one octave up.
int scaleSemitone(int scale, int degree);

// Playback directions for the step clock.
enum class Direction : int {
  Forward = 0,
  Reverse,
  PingPong,
  Random,
};

const char* directionName(int direction);

}  // namespace acna::idm

