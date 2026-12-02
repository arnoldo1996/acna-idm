#include "UI/Inspector.h"

#include <algorithm>
#include <cmath>

#include "Core/Pattern.h"
#include "Core/Types.h"
#include "Plugin/PluginProcessor.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

namespace acna::idm::ui {
namespace {
juce::String trackId(int track, const char* suffix) {
  return "t" + juce::String(track) + "_" + suffix;
}

// Adding the items before the attachment is constructed is essential: the
// ComboBoxAttachment selects an item by index as soon as it is created.
struct ModelCombo : public juce::ComboBox {
  ModelCombo() {
    for (int i = 0; i < acna::kModelCount; ++i) {
      addItem(acna::modelInfo(i).name, i + 1);
    }
  }
};

struct EngineCombo : public juce::ComboBox {
  EngineCombo() {
    for (int i = 0; i < kEngineCount; ++i) {
      addItem(engineName(i), i + 1);
    }
  }
};
}  // namespace

struct Inspector::TrackPage : public juce::Component {
  TrackPage(AcnaIdmAudioProcessor& processor, int track,
            std::function<void()> onOpenSample)
      : processor_(processor),
        track_(track),
        sampleButton_("SAMPLE", Col::cyan),
        preview_("AUDITION", trackColour(track)) {
    sampleButton_.setTooltip("Load and slice a sample");
    sampleButton_.onClick = std::move(onOpenSample);
    addAndMakeVisible(sampleButton_);
    model_.setTooltip("Synthesis model for this track");
    preview_.setTooltip("Audition the selected track");
    preview_.onClick = [this] { processor_.previewNote(track_, 0, 0.82f); };
    addAndMakeVisible(model_);
    addAndMakeVisible(preview_);

    // Construct the attachment only after the combo has its items: JUCE's
    // ComboBoxAttachment resolves the current choice by index during its
    // initial update.
    modelAttachment_ = std::make_unique<
        juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor_.state(), trackId(track_, "model"), model_);

    engine_.setTooltip("Sound engine for this track");
    addAndMakeVisible(engine_);
    engineAttachment_ = std::make_unique<
        juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor_.state(), trackId(track_, "engine"), engine_);

    for (auto* label : {&engineLabel_, &modelLabel_}) {
      label->setFont(mono(8.0f, false));
      label->setColour(juce::Label::textColourId, Col::dim);
      label->setJustificationType(juce::Justification::centredLeft);
      label->setInterceptsMouseClicks(false, false);
      addAndMakeVisible(*label);
    }
    engineLabel_.setText("ENGINE", juce::dontSendNotification);
    modelLabel_.setText("MODEL", juce::dontSendNotification);
    updateModelEnabled();

    struct Def {
      const char* suffix;
      const char* label;
    };
    const Def defs[] = {
        {"tune", "TUNE"},     {"root", "ROOT"},   {"harmonics", "HARM"},
        {"timbre", "TIMBRE"}, {"morph", "MORPH"}, {"decay", "DECAY"},
        {"lpg", "COLOUR"},    {"gate", "GATE"},   {"pan", "PAN"},
        {"send", "SEND"}};
    int index = 0;
    for (const auto& def : defs) {
      auto knob = std::make_unique<ParamKnob>(
          processor.state(), trackId(track, def.suffix), def.label,
          index % 3 == 1 ? Col::cyan : trackColour(track), true);
      knob->getSlider().onDragStart = [this] {
        processor_.pushUndoState("Track parameter");
      };
      addAndMakeVisible(*knob);
      knobs_.push_back(std::move(knob));
      ++index;
    }
  }

  void updateModelEnabled() {
    auto* p = processor_.state().getRawParameterValue(
        trackId(track_, "engine"));
    const int engine = p ? static_cast<int>(std::lround(p->load())) : 0;
    const bool plaits = engine == 0;
    model_.setEnabled(plaits);
    model_.setAlpha(plaits ? 1.0f : 0.42f);
    model_.setTooltip(plaits
                          ? "Plaits synthesis model"
                          : "Plaits model (active when ENGINE is PLAITS)");
  }

  void resized() override {
    auto area = getLocalBounds();
    auto engineRow = area.removeFromTop(23);
    engineLabel_.setBounds(engineRow.removeFromLeft(46));
    sampleButton_.setBounds(engineRow.removeFromRight(60).reduced(0, 1));
    engineRow.removeFromRight(4);
    engine_.setBounds(engineRow);
    area.removeFromTop(3);
    auto top = area.removeFromTop(23);
    modelLabel_.setBounds(top.removeFromLeft(46));
    preview_.setBounds(top.removeFromRight(72).reduced(0, 1));
    top.removeFromRight(4);
    model_.setBounds(top);

    const int columns = 5;
    const int rows = 2;
    const int cellW = area.getWidth() / columns;
    const int cellH = std::min(98, (area.getHeight() - 6) / rows);
    const int topOffset =
        std::max(0, (area.getHeight() - (cellH * rows + 6)) / 2);
    for (int i = 0; i < static_cast<int>(knobs_.size()); ++i) {
      const int col = i % columns;
      const int row = i / columns;
      knobs_[static_cast<size_t>(i)]->setBounds(
          area.getX() + col * cellW,
          area.getY() + topOffset + row * (cellH + 6), cellW, cellH);
    }
  }

  AcnaIdmAudioProcessor& processor_;
  int track_;
  ModelCombo model_;
  std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
      modelAttachment_;
  EngineCombo engine_;
  std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
      engineAttachment_;
  juce::Label engineLabel_;
  juce::Label modelLabel_;
  FlatButton sampleButton_;
  FlatButton preview_;
  std::vector<std::unique_ptr<ParamKnob>> knobs_;
};

struct Inspector::StepPanel : public juce::Component {
  explicit StepPanel(AcnaIdmAudioProcessor& processor)
      : processor_(processor),
        velocity_("VELOCITY", 0.0f, 1.0f, Col::magenta),
        probability_("PROBABILITY", 0.0f, 1.0f, Col::cyan),
        pitch_("PITCH", -24.0f, 24.0f, Col::acid, true),
        gate_("GATE LENGTH", 0.2f, 3.0f, Col::amber),
        slice_("SLICE", 0.0f, 63.0f, Col::cyan, true),
        lock_("TIMBRE LOCK", 0.0f, 1.0f, Col::violet),
        audition_("AUDITION", Col::acid),
        reset_("RESET", Col::dim) {
    velocity_.getValue = [this] { return step().velocity.load(); };
    velocity_.setValue = [this](float v) { step().velocity.store(v); };
    velocity_.format = [](float v) { return percent(v); };

    probability_.getValue = [this] { return step().probability.load(); };
    probability_.setValue = [this](float v) { step().probability.store(v); };
    probability_.format = [](float v) { return percent(v); };

    pitch_.getValue = [this] { return static_cast<float>(step().note.load()); };
    pitch_.setValue = [this](float v) {
      step().note.store(static_cast<int>(std::lround(v)));
    };
    pitch_.format = [this](float v) {
      return noteName(processor_.trackRootNote(processor_.selectedTrack()) +
                      static_cast<int>(std::lround(v)));
    };

    gate_.getValue = [this] { return step().gate.load(); };
    gate_.setValue = [this](float v) { step().gate.store(v); };
    gate_.format = [](float v) { return juce::String(v, 2) + "x"; };

    slice_.getValue = [this] { return static_cast<float>(step().slice.load()); };
    slice_.setValue = [this](float v) {
      step().slice.store(static_cast<int>(std::lround(v)));
    };
    slice_.format = [](float v) {
      return "S" + juce::String(static_cast<int>(std::lround(v)) + 1)
                       .paddedLeft('0', 2);
    };
    slice_.onReset = [this] { step().slice.store(0); refresh(); };

    lock_.getValue = [this] {
      const float value = step().lock.load();
      return value < 0.0f ? 0.0f : value;
    };
    lock_.setValue = [this](float v) { step().lock.store(v); };
    lock_.onReset = [this] { step().lock.store(-1.0f); refresh(); };
    lock_.format = [this](float v) {
      return step().lock.load() < 0.0f ? juce::String("--") : percent(v);
    };

    for (int i = 0; i < 4; ++i) {
      ratchet_[i] = std::make_unique<FlatButton>(juce::String(i + 1),
                                                 Col::acid, false);
      ratchet_[i]->onClick = [this, i] {
        processor_.pushUndoState("Ratchet");
        step().ratchet.store(i + 1);
        refresh();
      };
      addAndMakeVisible(*ratchet_[i]);
    }

    audition_.onClick = [this] {
      processor_.previewNote(processor_.selectedTrack(), step().note.load(),
                             step().velocity.load());
    };
    reset_.onClick = [this] {
      processor_.pushUndoState("Reset step");
      step().reset();
      refresh();
    };

    for (auto* slider : {&velocity_, &probability_, &pitch_, &gate_, &slice_,
                         &lock_}) {
      slider->onGestureStart = [this] {
        processor_.pushUndoState("Step value");
      };
    }

    addAndMakeVisible(velocity_);
    addAndMakeVisible(probability_);
    addAndMakeVisible(pitch_);
    addAndMakeVisible(gate_);
    addAndMakeVisible(slice_);
    addAndMakeVisible(lock_);
    addAndMakeVisible(audition_);
    addAndMakeVisible(reset_);
  }

  acna::idm::Step& step() {
    return processor_.engine().patterns().step(processor_.currentPattern(),
                                               processor_.selectedTrack(),
                                               processor_.selectedStep());
  }

  void refresh() {
    velocity_.refresh();
    probability_.refresh();
    pitch_.refresh();
    gate_.refresh();
    slice_.refresh();
    lock_.refresh();

    const int ratchet = step().ratchet.load();
    for (int i = 0; i < 4; ++i) {
      const bool active = ratchet == i + 1;
      if (ratchet_[i]->getToggleState() != active) {
        ratchet_[i]->setToggleState(active, juce::dontSendNotification);
      }
    }
    if (lastStep_ != processor_.selectedStep() ||
        lastTrack_ != processor_.selectedTrack()) {
      lastStep_ = processor_.selectedStep();
      lastTrack_ = processor_.selectedTrack();
      repaint();
    }
  }

  bool usesPads() const { return getHeight() >= 236; }

  int currentScale() const {
    return std::max(0, std::min(4, static_cast<int>(std::lround(
                                       processor_.state()
                                           .getRawParameterValue("gen_scale")
                                           ->load()))));
  }

  void paint(juce::Graphics& g) override {
    drawLabel(g, {0, 0, getWidth(), 16},
              "STEP " + juce::String(processor_.selectedStep() + 1).paddedLeft('0', 2),
              Col::text, 10.0f, true, juce::Justification::centredLeft);
    drawLabel(g, {70, 0, getWidth() - 70, 16}, trackName(processor_.selectedTrack()),
              trackColour(processor_.selectedTrack()), 9.0f, true,
              juce::Justification::centredLeft);
    drawLabel(g, {0, 174, 50, 16}, "RATCHET", Col::dim, 8.0f,
              false, juce::Justification::centredLeft);

    if (usesPads()) {
      const int padH = 26;
      const int padY = getHeight() - padH - 2;
      const int labelW = 46;
      drawLabel(g, {0, padY, labelW, padH}, "PADS", Col::dim, 8.0f, false,
                juce::Justification::centredLeft);
      const int padW = (getWidth() - labelW) / 8;
      const int scale = currentScale();
      for (int i = 0; i < 8; ++i) {
        auto rect = juce::Rectangle<int>(labelW + i * padW, padY, padW - 2, padH)
                        .toFloat()
                        .reduced(1.0f);
        fillChamfer(g, rect, trackColour(processor_.selectedTrack()).withAlpha(0.18f),
                    4.0f);
        strokeChamfer(g, rect,
                      trackColour(processor_.selectedTrack()).withAlpha(0.55f),
                      4.0f, 1.0f);
        const int note = processor_.trackRootNote(processor_.selectedTrack()) +
                         scaleSemitone(scale, i);
        drawLabel(g, rect.toNearestInt(), noteName(note), Col::text, 8.0f, true,
                  juce::Justification::centred);
      }
    }
  }

  void mouseDown(const juce::MouseEvent& event) override {
    if (!usesPads()) {
      return;
    }
    const int padH = 26;
    const int padY = getHeight() - padH - 2;
    if (event.y < padY || event.y >= padY + padH) {
      return;
    }
    const int labelW = 46;
    const int padW = (getWidth() - labelW) / 8;
    if (padW <= 0 || event.x < labelW) {
      return;
    }
    const int index = std::min(7, (event.x - labelW) / padW);
    processor_.previewNote(processor_.selectedTrack(),
                           scaleSemitone(currentScale(), index), 0.85f);
  }

  void resized() override {
    auto area = getLocalBounds();
    area.removeFromTop(18);
    const int sliderH = 26;
    velocity_.setBounds(area.removeFromTop(sliderH));
    probability_.setBounds(area.removeFromTop(sliderH));
    pitch_.setBounds(area.removeFromTop(sliderH));
    gate_.setBounds(area.removeFromTop(sliderH));
    slice_.setBounds(area.removeFromTop(sliderH));
    lock_.setBounds(area.removeFromTop(sliderH));

    auto ratchetRow = area.removeFromTop(24);
    ratchetRow.removeFromLeft(52);
    for (int i = 0; i < 4; ++i) {
      ratchet_[i]->setBounds(ratchetRow.removeFromLeft(40).reduced(1));
      ratchetRow.removeFromLeft(3);
    }
    area.removeFromTop(4);
    auto buttons = area.removeFromTop(26);
    audition_.setBounds(buttons.removeFromLeft(110).reduced(1));
    buttons.removeFromLeft(6);
    reset_.setBounds(buttons.removeFromLeft(80).reduced(1));
  }

  AcnaIdmAudioProcessor& processor_;
  MiniSlider velocity_;
  MiniSlider probability_;
  MiniSlider pitch_;
  MiniSlider gate_;
  MiniSlider slice_;
  MiniSlider lock_;
  std::unique_ptr<FlatButton> ratchet_[4];
  FlatButton audition_;
  FlatButton reset_;
  int lastStep_ = -1;
  int lastTrack_ = -1;
};

Inspector::Inspector(AcnaIdmAudioProcessor& processor) : processor_(processor) {
  for (int t = 0; t < kTracks; ++t) {
    pages_[static_cast<size_t>(t)] =
        std::make_unique<TrackPage>(processor_, t, [this] {
          if (onOpenSample) {
            onOpenSample();
          }
        });
    addAndMakeVisible(*pages_[static_cast<size_t>(t)]);
  }
  stepPanel_ = std::make_unique<StepPanel>(processor_);
  addAndMakeVisible(*stepPanel_);
  showTrack(processor_.selectedTrack());
  startTimerHz(15);
}

Inspector::~Inspector() = default;

void Inspector::showTrack(int track) {
  track = std::max(0, std::min(kTracks - 1, track));
  lastTrack_ = track;
  for (int t = 0; t < kTracks; ++t) {
    pages_[static_cast<size_t>(t)]->setVisible(t == track);
  }
  repaint();
}

void Inspector::timerCallback() {
  if (processor_.selectedTrack() != lastTrack_) {
    showTrack(processor_.selectedTrack());
  }
  if (auto& page = pages_[static_cast<size_t>(processor_.selectedTrack())]) {
    page->updateModelEnabled();
  }
  stepPanel_->refresh();
  if (lastStep_ != processor_.selectedStep()) {
    lastStep_ = processor_.selectedStep();
    repaint();
  }
}

void Inspector::paint(juce::Graphics& g) {
  auto bounds = getLocalBounds().toFloat();
  drawPanel(g, bounds, trackColour(processor_.selectedTrack()), 8.0f, true);

  auto area = getLocalBounds().reduced(10);
  auto header = area.removeFromTop(26);
  drawLabel(g, header.removeFromLeft(60), "TRACK", Col::dim, 9.0f, false);
  drawLabel(g, header.removeFromLeft(34),
            juce::String(processor_.selectedTrack() + 1).paddedLeft('0', 2),
            trackColour(processor_.selectedTrack()), 11.0f, true);
  drawLabel(g, header.removeFromLeft(140),
            trackName(processor_.selectedTrack()), Col::text, 14.0f, true);
  drawLabel(g, header, "SOUND", Col::dim, 9.0f, false,
            juce::Justification::centredRight);
}

void Inspector::resized() {
  auto area = getLocalBounds().reduced(10);
  area.removeFromTop(26);
  const int soundHeight = std::min(250, std::max(190, area.getHeight() - 250));
  auto sound = area.removeFromTop(soundHeight);
  for (auto& page : pages_) {
    page->setBounds(sound);
  }
  area.removeFromTop(6);
  stepPanel_->setBounds(area);
}

}  // namespace acna::idm::ui


