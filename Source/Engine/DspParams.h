#pragma once

#include "Core/IdmTypes.h"

namespace acna::idm {

struct TrackParams {
  int engine = 0;
  int model = 0;
  int rootNote = 60;
  float level = 0.8f;
  float pan = 0.0f;
  float send = 0.0f;
  float tune = 0.0f;
  float harmonics = 0.5f;
  float timbre = 0.5f;
  float morph = 0.5f;
  float decay = 0.5f;
  float lpg = 0.5f;
  float gate = 0.6f;
  bool mute = false;
  bool solo = false;
};

struct MasterFxParams {
  float drive = 0.0f;
  float crush = 0.0f;
  float delayMs = 260.0f;
  float feedback = 0.32f;
  float delayMix = 0.12f;
  float reverbSize = 0.55f;
  float reverbMix = 0.14f;
  float master = 0.8f;
};

struct EngineParams {
  float bpm = 132.0f;
  float swing = 0.12f;
  float humanize = 0.0f;
  bool playing = false;
  int direction = 0;
  bool chain = false;
  int pattern = 0;
  TrackParams track[kTracks];
  MasterFxParams fx;
};

inline EngineParams defaultEngineParams() {
  EngineParams p;
  for (int t = 0; t < kTracks; ++t) {
    const auto& d = trackDefault(t);
    auto& tp = p.track[t];
    tp.engine = d.engine;
    tp.model = d.model;
    tp.rootNote = d.rootNote;
    tp.level = d.level;
    tp.pan = d.pan;
    tp.send = d.send;
    tp.tune = d.tune;
    tp.harmonics = d.harmonics;
    tp.timbre = d.timbre;
    tp.morph = d.morph;
    tp.decay = d.decay;
    tp.lpg = d.lpg;
    tp.gate = d.gate;
  }
  return p;
}

}  // namespace acna::idm
