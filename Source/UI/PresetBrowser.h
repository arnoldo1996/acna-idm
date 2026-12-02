#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Plugin/PresetManager.h"
#include "UI/Widgets.h"

class AcnaIdmAudioProcessor;

namespace acna::idm::ui {

class PresetBrowserComponent : public juce::Component {
 public:
  explicit PresetBrowserComponent(AcnaIdmAudioProcessor& processor);
  ~PresetBrowserComponent() override;

  void paint(juce::Graphics&) override;
  void resized() override;

 private:
  struct Model;

  void refresh();
  void loadSelected();
  void saveCurrent();
  void deleteSelected();
  void createFactory();

  AcnaIdmAudioProcessor& processor_;
  std::unique_ptr<Model> model_;
  juce::ListBox list_{"presets", nullptr};
  juce::TextEditor nameEditor_;
  FlatButton saveButton_{"SAVE CURRENT", Col::acid};
  FlatButton loadButton_{"LOAD", Col::cyan};
  FlatButton deleteButton_{"DELETE", Col::red};
  FlatButton factoryButton_{"FACTORY SET", Col::violet};
  FlatButton refreshButton_{"REFRESH", Col::dim};
  std::vector<PresetInfo> items_;
  juce::String status_;
};

class PresetBrowserWindow : public juce::DocumentWindow {
 public:
  PresetBrowserWindow(AcnaIdmAudioProcessor& processor,
                      std::function<void()> onClosed);
  ~PresetBrowserWindow() override = default;

  void closeButtonPressed() override;

 private:
  std::function<void()> onClosed_;
};

}  // namespace acna::idm::ui
