#include "Plugin/PresetManager.h"

#include <algorithm>

#include "AcnaUserPaths.h"

namespace acna::idm {

PresetManager::PresetManager()
    : folder_(userpaths::presets("IDM")) {
  folder_.createDirectory();
}

std::vector<PresetInfo> PresetManager::scan() const {
  std::vector<PresetInfo> result;
  for (const auto& file :
       folder_.findChildFiles(juce::File::findFiles, false, "*.idm")) {
    if (file.existsAsFile()) {
      result.push_back({file.getFileNameWithoutExtension(), file});
    }
  }
  std::sort(result.begin(), result.end(),
            [](const PresetInfo& a, const PresetInfo& b) {
              return a.name.compareIgnoreCase(b.name) < 0;
            });
  return result;
}

bool PresetManager::save(const juce::String& name,
                         const juce::MemoryBlock& data, juce::String& error) {
  auto safe = juce::File::createLegalFileName(name).trim();
  if (safe.isEmpty()) {
    error = "Preset name is empty";
    return false;
  }
  const auto file = folder_.getChildFile(safe + ".idm");
  if (!file.replaceWithData(data.getData(), data.getSize())) {
    error = "Could not write the preset file";
    return false;
  }
  return true;
}

bool PresetManager::load(const PresetInfo& info, juce::MemoryBlock& data,
                         juce::String& error) const {
  if (!info.file.existsAsFile()) {
    error = "Preset file is missing";
    return false;
  }
  if (!info.file.loadFileAsData(data) || data.getSize() == 0) {
    error = "Could not read the preset file";
    return false;
  }
  return true;
}

bool PresetManager::remove(const PresetInfo& info, juce::String& error) const {
  if (!info.file.deleteFile()) {
    error = "Could not delete the preset file";
    return false;
  }
  return true;
}

}  // namespace acna::idm
