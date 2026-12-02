#pragma once

#include <vector>

#include <juce_core/juce_core.h>

namespace acna::idm {

struct PresetInfo {
  juce::String name;
  juce::File file;
};

// Full-state .idm presets, stored in the shared ACNA user-data folder.
class PresetManager {
 public:
  PresetManager();

  juce::File folder() const { return folder_; }
  std::vector<PresetInfo> scan() const;

  bool save(const juce::String& name, const juce::MemoryBlock& data,
            juce::String& error);
  bool load(const PresetInfo& info, juce::MemoryBlock& data,
            juce::String& error) const;
  bool remove(const PresetInfo& info, juce::String& error) const;

 private:
  juce::File folder_;
};

}  // namespace acna::idm
