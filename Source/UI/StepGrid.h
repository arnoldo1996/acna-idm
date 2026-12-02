#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

namespace acna::idm {
class GrooveEngine;
}

class AcnaIdmAudioProcessor;

namespace acna::idm::ui {

class StepGrid : public juce::Component, private juce::Timer {
 public:
  enum class EditMode {
    Trigger = 0,
    Velocity,
    Probability,
    Ratchet,
    Note,
    Gate,
    Lock,
    Slice,
  };

  explicit StepGrid(AcnaIdmAudioProcessor& processor);

  void setEditMode(EditMode mode) {
    mode_ = mode;
    repaint();
  }
  EditMode editMode() const { return mode_; }

  void paint(juce::Graphics&) override;
  void mouseDown(const juce::MouseEvent&) override;
  void mouseDrag(const juce::MouseEvent&) override;
  void mouseUp(const juce::MouseEvent&) override;
  void mouseMove(const juce::MouseEvent&) override;
  void mouseExit(const juce::MouseEvent&) override;
  void mouseDoubleClick(const juce::MouseEvent&) override;

  std::function<void(int, int)> onStepSelected;
  std::function<void()> onEditStart;

 private:
  struct Cell {
    int track = -1;
    int step = -1;
    juce::Rectangle<float> bounds;
  };

  void timerCallback() override;
  Cell cellAt(juce::Point<int> position) const;
  void applyEdit(const Cell& cell, float yNormalised);
  void clearStep(const Cell& cell);
  void paintStep(juce::Graphics&, const Cell& cell, int pattern,
                 int length, int playhead, bool activeColumn);
  void paintRuler(juce::Graphics&, int length, int playhead, float rulerHeight,
                  float cellWidth);

  AcnaIdmAudioProcessor& processor_;
  EditMode mode_ = EditMode::Trigger;
  Cell hover_;
  Cell paintCell_;
  bool paintingOn_ = false;
  bool dragging_ = false;
  int lastPlayhead_ = -2;
  float rowHeight_ = 0.0f;
  float cellWidth_ = 0.0f;
  int visibleSteps_ = 16;
  float rulerHeight_ = 22.0f;
};

}  // namespace acna::idm::ui

