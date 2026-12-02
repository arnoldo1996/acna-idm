// Renders a short performance with the same engine and sequencer that run in
// the plug-in. Useful as a smoke test, a demo and a reference render.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "Core/IdmTypes.h"
#include "Engine/DspParams.h"
#include "Engine/GrooveEngine.h"

namespace {

using namespace acna::idm;

void writeU16(std::vector<uint8_t>& out, uint16_t v) {
  out.push_back(static_cast<uint8_t>(v & 0xff));
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xff));
}

void writeU32(std::vector<uint8_t>& out, uint32_t v) {
  for (int i = 0; i < 4; ++i) {
    out.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xff));
  }
}

bool writeWav16(const std::string& path, const std::vector<float>& interleaved,
                int sampleRate) {
  const uint32_t frames =
      static_cast<uint32_t>(interleaved.size() / 2);
  const uint32_t dataBytes = frames * 2 * 2;

  std::vector<uint8_t> header;
  header.reserve(44);
  header.insert(header.end(), {'R', 'I', 'F', 'F'});
  writeU32(header, 36 + dataBytes);
  header.insert(header.end(), {'W', 'A', 'V', 'E'});
  header.insert(header.end(), {'f', 'm', 't', ' '});
  writeU32(header, 16);
  writeU16(header, 1);  // PCM
  writeU16(header, 2);  // stereo
  writeU32(header, static_cast<uint32_t>(sampleRate));
  writeU32(header, static_cast<uint32_t>(sampleRate * 2 * 2));
  writeU16(header, 4);
  writeU16(header, 16);
  header.insert(header.end(), {'d', 'a', 't', 'a'});
  writeU32(header, dataBytes);

  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (f == nullptr) {
    std::printf("Could not open %s for writing\n", path.c_str());
    return false;
  }
  std::fwrite(header.data(), 1, header.size(), f);
  std::vector<int16_t> pcm(static_cast<size_t>(frames) * 2);
  for (size_t i = 0; i < pcm.size(); ++i) {
    const float clamped = std::max(-1.0f, std::min(1.0f, interleaved[i]));
    pcm[i] = static_cast<int16_t>(std::lrint(clamped * 32767.0f));
  }
  std::fwrite(pcm.data(), sizeof(int16_t), pcm.size(), f);
  std::fclose(f);
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  const std::string path = argc > 1 ? argv[1] : "ACNA_IDM_demo.wav";
  const double seconds = argc > 2 ? std::atof(argv[2]) : 16.0;
  int solo = -1;
  for (int i = 3; i + 1 < argc; ++i) {
    if (std::strcmp(argv[i], "--solo") == 0) {
      solo = std::atoi(argv[i + 1]);
    }
  }

  GrooveEngine engine;
  engine.prepare(48000.0, 512);

  EngineParams params = defaultEngineParams();
  params.playing = true;
  params.bpm = 132.0f;
  params.swing = 0.14f;
  params.humanize = 0.18f;
  params.chain = true;
  params.pattern = 0;
  params.fx.drive = 0.18f;
  params.fx.crush = 0.16f;
  params.fx.delayMs = 250.0f;
  params.fx.feedback = 0.36f;
  params.fx.delayMix = 0.18f;
  params.fx.reverbSize = 0.62f;
  params.fx.reverbMix = 0.2f;
  params.fx.master = 0.68f;
  if (solo >= 0 && solo < kTracks) {
    for (int t = 0; t < kTracks; ++t) {
      params.track[t].solo = t == solo;
    }
  }

  const int totalFrames = static_cast<int>(seconds * 48000.0);
  std::vector<float> buffer(static_cast<size_t>(totalFrames) * 2, 0.0f);
  constexpr int kBlock = 512;
  float peak = 0.0f;
  double energy = 0.0;
  for (int pos = 0; pos < totalFrames; pos += kBlock) {
    const int n = std::min(kBlock, totalFrames - pos);
    engine.process(buffer.data() + static_cast<size_t>(pos) * 2, n, 2, params);
  }
  for (float v : buffer) {
    peak = std::max(peak, std::fabs(v));
    energy += static_cast<double>(v) * v;
  }
  const float rms = static_cast<float>(
      std::sqrt(energy / static_cast<double>(buffer.size())));
  if (peak > 0.9f && peak > 0.0f) {
    const float gain = 0.9f / peak;
    for (float& v : buffer) {
      v *= gain;
    }
    peak = 0.9f;
  }

  if (!writeWav16(path, buffer, 48000)) {
    return 1;
  }
  std::printf("Rendered %.1f s to %s\n", seconds, path.c_str());
  std::printf("Peak %.3f  RMS %.3f  voices %d  dropped hits %u\n", peak, rms,
              engine.activeVoices(), engine.droppedHits());
  return 0;
}
