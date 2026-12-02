#include "UI/PresetBrowser.h"

#include <algorithm>

#include "Plugin/PluginProcessor.h"
#include "UI/Theme.h"

namespace acna::idm::ui {

struct PresetBrowserComponent::Model : public juce::ListBoxModel {
  explicit Model(PresetBrowserComponent& ownerIn) : owner(ownerIn) {}

  int getNumRows() override { return static_cast<int>(items.size()); }

  void paintListBoxItem(int row, juce::Graphics& g, int width, int height,
                        bool selected) override {
    if (row < 0 || row >= static_cast<int>(items.size())) {
      return;
    }
    if (selected) {
      g.setColour(Col::acid.withAlpha(0.16f));
      g.fillRect(0, 0, width, height);
      g.setColour(Col::acid.withAlpha(0.6f));
      g.fillRect(0, 0, 2, height);
    }
    g.setColour(selected ? Col::text : Col::dim);
    g.setFont(mono(11.0f, selected));
    g.drawText(items[static_cast<size_t>(row)].name, 12, 0, width - 24, height,
               juce::Justification::centredLeft, true);
    g.setColour(Col::line);
    g.fillRect(10, height - 1, width - 20, 1);
  }

  void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override {
    owner.loadSelected();
  }

  PresetBrowserComponent& owner;
  std::vector<PresetInfo> items;
};

PresetBrowserComponent::PresetBrowserComponent(
    AcnaIdmAudioProcessor& processor)
    : processor_(processor) {
  model_ = std::make_unique<Model>(*this);
  list_.setModel(model_.get());
  list_.setRowHeight(27);
  list_.setMultipleSelectionEnabled(false);
  list_.setColour(juce::ListBox::backgroundColourId, Col::panel);
  list_.setColour(juce::ListBox::outlineColourId, Col::line);
  list_.setOutlineThickness(1);
  addAndMakeVisible(list_);

  nameEditor_.setFont(mono(12.0f));
  nameEditor_.setColour(juce::TextEditor::backgroundColourId, Col::panel2);
  nameEditor_.setColour(juce::TextEditor::textColourId, Col::text);
  nameEditor_.setColour(juce::TextEditor::outlineColourId, Col::line);
  nameEditor_.setColour(juce::TextEditor::focusedOutlineColourId, Col::acid);
  nameEditor_.setText(processor_.currentPreset().isNotEmpty()
                          ? processor_.currentPreset()
                          : "My IDM Preset");
  nameEditor_.onReturnKey = [this] { saveCurrent(); };
  addAndMakeVisible(nameEditor_);

  saveButton_.onClick = [this] { saveCurrent(); };
  loadButton_.onClick = [this] { loadSelected(); };
  deleteButton_.onClick = [this] { deleteSelected(); };
  factoryButton_.onClick = [this] { createFactory(); };
  refreshButton_.onClick = [this] { refresh(); };
  addAndMakeVisible(saveButton_);
  addAndMakeVisible(loadButton_);
  addAndMakeVisible(deleteButton_);
  addAndMakeVisible(factoryButton_);
  addAndMakeVisible(refreshButton_);

  refresh();
  if (items_.empty()) {
    // First run: seed the browser with the factory bank.
    processor_.createFactoryPresets();
    refresh();
  }
}

PresetBrowserComponent::~PresetBrowserComponent() {
  list_.setModel(nullptr);
}

void PresetBrowserComponent::refresh() {
  const int selected = list_.getSelectedRow();
  items_ = processor_.presets().scan();
  model_->items = items_;
  list_.updateContent();
  if (!items_.empty()) {
    const int row = std::max(0, std::min(selected,
                                        static_cast<int>(items_.size()) - 1));
    list_.selectRow(row);
  }
  status_ = juce::String(static_cast<int>(items_.size())) + " PRESETS  //  " +
            processor_.presets().folder().getFullPathName() +
            (processor_.currentPreset().isNotEmpty()
                 ? "  //  CURRENT: " + processor_.currentPreset()
                 : "");
  repaint();
}

void PresetBrowserComponent::loadSelected() {
  const int row = list_.getSelectedRow();
  if (row < 0 || row >= static_cast<int>(items_.size())) {
    status_ = "SELECT A PRESET FIRST";
    repaint();
    return;
  }
  juce::String error;
  if (processor_.loadPreset(items_[static_cast<size_t>(row)].name, error)) {
    nameEditor_.setText(processor_.currentPreset());
    status_ = "LOADED  //  " + processor_.currentPreset();
    refresh();
  } else {
    status_ = "LOAD FAILED  //  " + error;
    repaint();
  }
}

void PresetBrowserComponent::saveCurrent() {
  auto name = nameEditor_.getText().trim();
  if (name.isEmpty()) {
    name = "Untitled";
  }
  juce::String error;
  if (processor_.savePreset(name, error)) {
    status_ = "SAVED  //  " + name;
    refresh();
    for (size_t i = 0; i < items_.size(); ++i) {
      if (items_[i].name == name) {
        list_.selectRow(static_cast<int>(i));
        break;
      }
    }
  } else {
    status_ = "SAVE FAILED  //  " + error;
    repaint();
  }
}

void PresetBrowserComponent::deleteSelected() {
  const int row = list_.getSelectedRow();
  if (row < 0 || row >= static_cast<int>(items_.size())) {
    status_ = "SELECT A PRESET FIRST";
    repaint();
    return;
  }
  const auto name = items_[static_cast<size_t>(row)].name;
  juce::String error;
  if (processor_.deletePreset(name, error)) {
    status_ = "DELETED  //  " + name;
    refresh();
  } else {
    status_ = "DELETE FAILED  //  " + error;
    repaint();
  }
}

void PresetBrowserComponent::createFactory() {
  processor_.createFactoryPresets();
  refresh();
  status_ = "FACTORY SET READY";
  repaint();
}

void PresetBrowserComponent::paint(juce::Graphics& g) {
  g.fillAll(Col::bg);
  auto bounds = getLocalBounds().toFloat();
  drawPanel(g, bounds, Col::amber, 8.0f, true);
  drawLabel(g, {20, 10, 320, 20}, "PRESET LAB", Col::text, 14.0f, true);
  drawLabel(g, {20, 30, getWidth() - 40, 14}, status_, Col::dim, 8.0f, false,
            juce::Justification::centredLeft);
}

void PresetBrowserComponent::resized() {
  auto area = getLocalBounds().reduced(16);
  area.removeFromTop(44);
  list_.setBounds(area.removeFromTop(std::max(180, area.getHeight() - 116)));
  area.removeFromTop(8);
  auto nameRow = area.removeFromTop(28);
  nameEditor_.setBounds(nameRow.removeFromLeft(320));
  nameRow.removeFromLeft(8);
  saveButton_.setBounds(nameRow.removeFromLeft(120).reduced(1));
  area.removeFromTop(8);
  auto buttons = area.removeFromTop(28);
  loadButton_.setBounds(buttons.removeFromLeft(82).reduced(1));
  buttons.removeFromLeft(5);
  deleteButton_.setBounds(buttons.removeFromLeft(82).reduced(1));
  buttons.removeFromLeft(10);
  factoryButton_.setBounds(buttons.removeFromLeft(106).reduced(1));
  buttons.removeFromLeft(5);
  refreshButton_.setBounds(buttons.removeFromLeft(82).reduced(1));
}

PresetBrowserWindow::PresetBrowserWindow(AcnaIdmAudioProcessor& processor,
                                         std::function<void()> onClosed)
    : DocumentWindow("ACNA IDM // PRESET LAB", Col::panel,
                     DocumentWindow::closeButton),
      onClosed_(std::move(onClosed)) {
  setUsingNativeTitleBar(true);
  setContentOwned(new PresetBrowserComponent(processor), true);
  setResizable(true, true);
  setResizeLimits(600, 380, 1100, 760);
  centreWithSize(760, 540);
  setAlwaysOnTop(true);
  setVisible(true);
}

void PresetBrowserWindow::closeButtonPressed() {
  if (onClosed_) {
    onClosed_();
  }
}

}  // namespace acna::idm::ui
