#include "UI/MainComponent.h"

#include <algorithm>
#include <cmath>

#include "AcnaBrand.h"
#include "Core/IdmTypes.h"
#include "Core/Pattern.h"
#include "Plugin/PluginProcessor.h"
#include "UI/SampleEditor.h"
#include "UI/HelpOverlay.h"
#include "UI/PresetBrowser.h"
#include "UI/SongEditor.h"

namespace acna::idm::ui {
namespace {
constexpr const char* kModeNames[8] = {"TRIG", "VEL", "PROB", "RATCH",
                                       "NOTE", "GATE", "LOCK", "SLICE"};
constexpr const char* kScaleShort[5] = {"MIN", "DOR", "PHY", "MAJ", "PEN"};
}  // namespace

MainComponent::MainComponent(AcnaIdmAudioProcessor& processor)
    : processor_(processor),
      grid_(processor),
      inspector_(processor),
      masterMeter_([this] { return processor_.masterPeak(); }, Col::acid, true) {
  setOpaque(true);
  setWantsKeyboardFocus(true);
  setLookAndFeel(&lookAndFeel_);

  addAndMakeVisible(grid_);
  addAndMakeVisible(inspector_);

  for (int t = 0; t < kTracks; ++t) {
    auto header = std::make_unique<TrackHeader>(
        processor_, t, [this](int track) {
          processor_.setSelectedTrack(track);
          repaint();
        });
    addAndMakeVisible(*header);
    trackHeaders_[static_cast<size_t>(t)] = std::move(header);
  }

  inspector_.onOpenSample = [this] { showSampleEditor(); };
  grid_.onEditStart = [this] { processor_.pushUndoState("Step edit"); };
  buildHeader();
  buildDeck();
  updateButtonStates();
  startTimerHz(20);
}

MainComponent::~MainComponent() {
  helpWindow_.reset();
  presetWindow_.reset();
  songWindow_.reset();
  sampleWindow_.reset();
  stopTimer();
  setLookAndFeel(nullptr);
}

void MainComponent::buildHeader() {
  bpmKnob_ = std::make_unique<ParamKnob>(processor_.state(), "bpm", "TEMPO",
                                         Col::acid, true);
  swingKnob_ = std::make_unique<ParamKnob>(processor_.state(), "swing", "SWING",
                                           Col::cyan, true);
  humanKnob_ = std::make_unique<ParamKnob>(processor_.state(), "humanize",
                                           "HUMAN", Col::magenta, true);
  addAndMakeVisible(*bpmKnob_);
  addAndMakeVisible(*swingKnob_);
  addAndMakeVisible(*humanKnob_);
  for (auto* knob : {bpmKnob_.get(), swingKnob_.get(), humanKnob_.get()}) {
    knob->getSlider().onDragStart = [this] {
      processor_.pushUndoState("Transport");
    };
  }

  playButton_.setClickingTogglesState(false);
  playButton_.onClick = [this] {
    processor_.toggleTransport();
    updateButtonStates();
    repaint(headerRect_);
  };
  addAndMakeVisible(playButton_);

  chainAttachment_ = std::make_unique<
      juce::AudioProcessorValueTreeState::ButtonAttachment>(
      processor_.state(), "chain", chainButton_);
  chainButton_.onClick = [this] {
    processor_.pushUndoState("Chain mode");
  };
  addAndMakeVisible(chainButton_);

  panicButton_.onClick = [this] {
    processor_.panic();
    updateButtonStates();
    repaint();
  };
  addAndMakeVisible(panicButton_);

  songButton_.onClick = [this] { showSongEditor(); };
  addAndMakeVisible(songButton_);

  presetButton_.onClick = [this] { showPresetBrowser(); };
  addAndMakeVisible(presetButton_);

  helpButton_.setTooltip("Shortcuts and workflow");
  helpButton_.onClick = [this] { showHelp(); };
  addAndMakeVisible(helpButton_);

  undoButton_.setTooltip("Undo (Ctrl+Z)");
  undoButton_.onClick = [this] { undoEdit(); };
  redoButton_.setTooltip("Redo (Ctrl+Shift+Z)");
  redoButton_.onClick = [this] { redoEdit(); };
  addAndMakeVisible(undoButton_);
  addAndMakeVisible(redoButton_);

  directionButton_.onClick = [this] { cycleDirection(); };
  addAndMakeVisible(directionButton_);

  lengthMinus_.onClick = [this] {
    processor_.pushUndoState("Pattern length");
    processor_.setPatternLength(processor_.patternLength() - 1);
    grid_.repaint();
    repaint(headerRect_);
  };
  lengthPlus_.onClick = [this] {
    processor_.pushUndoState("Pattern length");
    processor_.setPatternLength(processor_.patternLength() + 1);
    grid_.repaint();
    repaint(headerRect_);
  };
  addAndMakeVisible(lengthMinus_);
  addAndMakeVisible(lengthPlus_);

  for (int i = 0; i < 4; ++i) {
    auto button = std::make_unique<FlatButton>(juce::String::charToString(
                                                   static_cast<juce::juce_wchar>('A' + i)),
                                               Col::acid, false);
    button->onClick = [this, i] { setPattern(i); };
    addAndMakeVisible(*button);
    patternButtons_[static_cast<size_t>(i)] = std::move(button);
  }

  for (int i = 0; i < 8; ++i) {
    auto button = std::make_unique<FlatButton>(kModeNames[i], Col::cyan, false);
    button->onClick = [this, i] { setEditMode(static_cast<StepGrid::EditMode>(i)); };
    addAndMakeVisible(*button);
    modeButtons_[static_cast<size_t>(i)] = std::move(button);
  }
}

void MainComponent::buildDeck() {
  struct FxDef {
    const char* id;
    const char* label;
    juce::Colour colour;
  };
  const FxDef defs[8] = {
      {"fx_drive", "DRIVE", Col::amber},
      {"fx_crush", "CRUSH", Col::magenta},
      {"fx_delay_ms", "DELAY", Col::cyan},
      {"fx_feedback", "FDBK", Col::cyan},
      {"fx_delay_mix", "D-MIX", Col::cyan},
      {"fx_reverb_size", "ROOM", Col::violet},
      {"fx_reverb_mix", "R-MIX", Col::violet},
      {"fx_master", "MASTER", Col::acid},
  };
  for (int i = 0; i < 8; ++i) {
    fxKnobs_[static_cast<size_t>(i)] = std::make_unique<ParamKnob>(
        processor_.state(), defs[i].id, defs[i].label, defs[i].colour, true);
    fxKnobs_[static_cast<size_t>(i)]->getSlider().onDragStart = [this] {
      processor_.pushUndoState("Master FX");
    };
    addAndMakeVisible(*fxKnobs_[static_cast<size_t>(i)]);
  }

  densityKnob_ = std::make_unique<ParamKnob>(processor_.state(), "gen_density",
                                             "DENSITY", Col::cyan, true);
  mutateKnob_ = std::make_unique<ParamKnob>(processor_.state(), "gen_amount",
                                            "MUTATE", Col::amber, true);
  for (auto* knob : {densityKnob_.get(), mutateKnob_.get()}) {
    knob->getSlider().onDragStart = [this] {
      processor_.pushUndoState("Generator amount");
    };
  }
  addAndMakeVisible(*densityKnob_);
  addAndMakeVisible(*mutateKnob_);

  for (int i = 0; i < 5; ++i) {
    auto button = std::make_unique<FlatButton>(kScaleShort[i], Col::cyan, false);
    button->onClick = [this, i] { setScale(i); };
    addAndMakeVisible(*button);
    scaleButtons_[static_cast<size_t>(i)] = std::move(button);
  }

  generateButton_.onClick = [this] {
    const float density =
        processor_.state().getRawParameterValue("gen_density")->load();
    processor_.pushUndoState("Generate pattern");
    processor_.generateCurrent(density, currentScale());
    grid_.repaint();
    repaint();
  };
  mutateButton_.onClick = [this] {
    const float amount =
        processor_.state().getRawParameterValue("gen_amount")->load();
    processor_.pushUndoState("Mutate pattern");
    processor_.mutateCurrent(amount, currentScale());
    grid_.repaint();
  };
  clearButton_.onClick = [this] {
    processor_.pushUndoState("Clear pattern");
    processor_.clearCurrent();
    grid_.repaint();
  };
  duplicateButton_.onClick = [this] {
    const int destination = (processor_.currentPattern() + 1) % 4;
    processor_.pushUndoState("Duplicate pattern");
    processor_.copyCurrentTo(destination);
    processor_.setPatternIndex(destination);
    updateButtonStates();
    grid_.repaint();
    repaint();
  };
  copyPatternButton_.setTooltip("Copy the current pattern (Ctrl+C)");
  copyPatternButton_.onClick = [this] { copyPatternToClipboard(); };
  pastePatternButton_.setTooltip("Paste into the current pattern (Ctrl+V)");
  pastePatternButton_.onClick = [this] { pastePatternFromClipboard(); };
  addAndMakeVisible(generateButton_);
  addAndMakeVisible(mutateButton_);
  addAndMakeVisible(clearButton_);
  addAndMakeVisible(duplicateButton_);
  addAndMakeVisible(copyPatternButton_);
  addAndMakeVisible(pastePatternButton_);

  addAndMakeVisible(masterMeter_);
}

void MainComponent::resized() {
  auto area = getLocalBounds().reduced(12);
  headerRect_ = area.removeFromTop(74);
  area.removeFromTop(8);
  bottomRect_ = area.removeFromBottom(180);
  area.removeFromBottom(8);
  modeRect_ = area.removeFromTop(32);
  area.removeFromTop(8);
  trackRect_ = area.removeFromLeft(212);
  area.removeFromLeft(10);
  inspectorRect_ = area.removeFromRight(320);
  area.removeFromRight(10);
  gridRect_ = area;

  grid_.setBounds(gridRect_);
  inspector_.setBounds(inspectorRect_);

  {
    auto modeArea = modeRect_.reduced(10, 5);
    modeArea.removeFromLeft(58);
    for (int i = 0; i < 8; ++i) {
      modeButtons_[static_cast<size_t>(i)]->setBounds(
          modeArea.removeFromLeft(60).reduced(1));
      modeArea.removeFromLeft(4);
    }
    auto right = modeArea.removeFromRight(319);
    helpButton_.setBounds(right.removeFromRight(54).reduced(1));
    right.removeFromRight(10);
    redoButton_.setBounds(right.removeFromRight(54).reduced(1));
    right.removeFromRight(6);
    undoButton_.setBounds(right.removeFromRight(54).reduced(1));
    right.removeFromRight(14);
    pastePatternButton_.setBounds(right.removeFromRight(64).reduced(1));
    right.removeFromRight(5);
    copyPatternButton_.setBounds(right.removeFromRight(58).reduced(1));
    modeArea.removeFromRight(8);
    hintRect_ = modeArea;
  }

  const int rowHeight = std::max(20, (trackRect_.getHeight() - 22) / kTracks);
  for (int t = 0; t < kTracks; ++t) {
    trackHeaders_[static_cast<size_t>(t)]->setBounds(
        trackRect_.getX(), trackRect_.getY() + 22 + t * rowHeight + 1,
        trackRect_.getWidth(), rowHeight - 2);
  }

  layoutHeader();
  layoutDeck();
}

void MainComponent::layoutHeader() {
  auto header = headerRect_.reduced(16, 9);
  header.removeFromLeft(224);
  statusRect_ = header.removeFromRight(164);
  header.removeFromRight(8);

  playButton_.setBounds(header.removeFromLeft(82).withSizeKeepingCentre(82, 36));
  header.removeFromLeft(8);

  bpmKnob_->setBounds(header.removeFromLeft(56).withSizeKeepingCentre(56, 54));
  header.removeFromLeft(4);
  swingKnob_->setBounds(header.removeFromLeft(56).withSizeKeepingCentre(56, 54));
  header.removeFromLeft(4);
  humanKnob_->setBounds(header.removeFromLeft(56).withSizeKeepingCentre(56, 54));
  header.removeFromLeft(8);

  auto patternGroup = header.removeFromLeft(140);
  patternLabelRect_ = patternGroup.removeFromTop(12);
  patternGroup = patternGroup.withTrimmedTop(4);
  for (int i = 0; i < 4; ++i) {
    patternButtons_[static_cast<size_t>(i)]->setBounds(
        patternGroup.removeFromLeft(32).withSizeKeepingCentre(32, 26));
    patternGroup.removeFromLeft(4);
  }
  header.removeFromLeft(6);

  chainButton_.setBounds(header.removeFromLeft(52).withSizeKeepingCentre(52, 26));
  header.removeFromLeft(6);

  auto lengthGroup = header.removeFromLeft(88).withSizeKeepingCentre(88, 46);
  lengthValueRect_ = lengthGroup.withTrimmedLeft(23)
                         .withTrimmedRight(23)
                         .withTrimmedTop(14)
                         .withTrimmedBottom(4);
  auto lengthControls = lengthGroup;
  lengthControls.removeFromTop(16);
  lengthMinus_.setBounds(
      lengthControls.removeFromLeft(22).withSizeKeepingCentre(22, 24));
  lengthPlus_.setBounds(
      lengthControls.removeFromRight(22).withSizeKeepingCentre(22, 24));
  header.removeFromLeft(6);

  auto directionGroup = header.removeFromLeft(66).withSizeKeepingCentre(66, 46);
  directionLabelRect_ = directionGroup.removeFromTop(12);
  directionButton_.setBounds(
      directionGroup.withTrimmedTop(2).withSizeKeepingCentre(66, 28));
  header.removeFromLeft(6);

  panicButton_.setBounds(header.removeFromLeft(52).withSizeKeepingCentre(52, 26));
  header.removeFromLeft(6);
  songButton_.setBounds(header.removeFromLeft(52).withSizeKeepingCentre(52, 26));
  header.removeFromLeft(6);
  presetButton_.setBounds(header.removeFromLeft(62).withSizeKeepingCentre(62, 26));
}

void MainComponent::layoutDeck() {
  auto deck = bottomRect_.reduced(12, 9);
  auto fxArea = deck.removeFromLeft(500);
  deck.removeFromLeft(12);
  auto genArea = deck.removeFromLeft(470);
  deck.removeFromLeft(12);
  auto outArea = deck;

  auto fxContent = fxArea;
  fxContent.removeFromTop(18);
  const int fxWidth = fxContent.getWidth() / 8;
  for (int i = 0; i < 8; ++i) {
    fxKnobs_[static_cast<size_t>(i)]->setBounds(
        fxContent.getX() + i * fxWidth, fxContent.getY(), fxWidth,
        fxContent.getHeight());
  }

  auto genContent = genArea;
  genContent.removeFromTop(18);
  auto genKnobs = genContent.removeFromLeft(128);
  densityKnob_->setBounds(genKnobs.removeFromLeft(62));
  genKnobs.removeFromLeft(4);
  mutateKnob_->setBounds(genKnobs.removeFromLeft(62));

  auto scaleRow = genContent.removeFromTop(24);
  const int scaleWidth = std::max(34, (genContent.getWidth() - 16) / 5);
  for (int i = 0; i < 5; ++i) {
    scaleButtons_[static_cast<size_t>(i)]->setBounds(
        scaleRow.removeFromLeft(scaleWidth).reduced(1));
    scaleRow.removeFromLeft(2);
  }
  genContent.removeFromTop(7);
  auto actionRow = genContent.removeFromTop(26);
  generateButton_.setBounds(actionRow.removeFromLeft(102).reduced(1));
  actionRow.removeFromLeft(5);
  mutateButton_.setBounds(actionRow.removeFromLeft(84).reduced(1));
  actionRow.removeFromLeft(5);
  clearButton_.setBounds(actionRow.removeFromLeft(70).reduced(1));
  actionRow.removeFromLeft(5);
  duplicateButton_.setBounds(actionRow.removeFromLeft(64).reduced(1));

  auto outContent = outArea;
  outContent.removeFromTop(18);
  auto meterArea = outContent.removeFromLeft(16);
  masterMeter_.setBounds(meterArea.reduced(2, 2));
  outputTextRect_ = outContent;
}

void MainComponent::paint(juce::Graphics& g) {
  g.fillAll(Col::bg);

  // Faint engineering grid.
  g.setColour(Col::white.withAlpha(0.012f));
  for (int x = 0; x < getWidth(); x += 64) {
    g.drawVerticalLine(x, 0.0f, static_cast<float>(getHeight()));
  }
  g.setColour(Col::white.withAlpha(0.008f));
  for (int y = 0; y < getHeight(); y += 8) {
    g.drawHorizontalLine(y, 0.0f, static_cast<float>(getWidth()));
  }

  // Header.
  {
    auto bounds = headerRect_.toFloat();
    juce::ColourGradient grad(Col::panel2, bounds.getTopLeft(), Col::panel,
                              bounds.getBottomLeft(), false);
    juce::Path p;
    chamferPath(p, bounds, 8.0f);
    g.setGradientFill(grad);
    g.fillPath(p);
    strokeChamfer(g, bounds, Col::line, 8.0f, 1.0f);
    g.setColour(Col::acid.withAlpha(0.9f));
    g.fillRect(bounds.getX() + 1.0f, bounds.getY() + 1.0f,
               bounds.getWidth() - 2.0f, 1.5f);

    const int x = headerRect_.getX() + 16;
    const int y = headerRect_.getY() + 10;
    acna::brand::drawMark(g, {(float)x, (float)y, 24.0f, 24.0f}, Col::white, Col::acid);
    auto idm = juce::Rectangle<float>(static_cast<float>(x + 66),
                                      static_cast<float>(y + 2), 46.0f, 21.0f);
    fillChamfer(g, idm, Col::acid, 4.0f);
    g.setColour(Col::bg);
    g.setFont(mono(12.5f, true));
    g.drawText("IDM", idm, juce::Justification::centred, false);
    drawLabel(g, {x, y + 27, 210, 12}, "EIGHT-TRACK IDM MACHINE", Col::dim,
              7.5f, false);
    drawLabel(g, {x, y + 39, 210, 10}, "16TH ENGINE // v0.1.0", Col::dim.withAlpha(0.7f),
              7.0f, false);

    if (patternLabelRect_.getWidth() > 0) {
      drawLabel(g, patternLabelRect_, "PATTERN", Col::dim, 8.0f, false);
    }
    if (!lengthValueRect_.isEmpty()) {
      drawLabel(g, {lengthValueRect_.getX(), lengthValueRect_.getY() - 14,
                    lengthValueRect_.getWidth(), 12},
                "STEPS", Col::dim, 8.0f, false,
                juce::Justification::centred);
      drawLabel(g, lengthValueRect_,
                juce::String(processor_.patternLength()).paddedLeft('0', 2),
                Col::text, 12.0f, true, juce::Justification::centred);
    }
    if (!directionLabelRect_.isEmpty()) {
      drawLabel(g, directionLabelRect_, "DIR", Col::dim, 8.0f, false,
                juce::Justification::centred);
    }

    if (!statusRect_.isEmpty()) {
      const float peak = processor_.masterPeak();
      const float db = peak > 1.0e-5f ? 20.0f * std::log10(peak) : -120.0f;
      const auto dbText = db <= -119.0f ? juce::String("-inf")
                                        : juce::String(db, 1) + " dB";
      const int sx = statusRect_.getX();
      const int sy = statusRect_.getY() + 4;
      drawLabel(g, {sx, sy, statusRect_.getWidth(), 11}, "VOICES", Col::dim,
                7.5f, false);
      drawLabel(g, {sx, sy, statusRect_.getWidth(), 11},
                juce::String(processor_.activeVoices()) + " / 08", Col::acid,
                9.0f, true, juce::Justification::centredRight);
      drawLabel(g, {sx, sy + 14, statusRect_.getWidth(), 11}, "PEAK", Col::dim,
                7.5f, false);
      drawLabel(g, {sx, sy + 14, statusRect_.getWidth(), 11}, dbText, Col::text,
                9.0f, true, juce::Justification::centredRight);
      drawLabel(g, {sx, sy + 28, statusRect_.getWidth(), 11}, "CLOCK", Col::dim,
                7.5f, false);
      const juce::String clock = processor_.transportPlaying() ? "RUN" : "STOP";
      drawLabel(g, {sx, sy + 28, statusRect_.getWidth(), 11}, clock,
                processor_.transportPlaying() ? Col::acid : Col::dim, 9.0f, true,
                juce::Justification::centredRight);
    }
  }

  // Mode bar.
  {
    auto bounds = modeRect_.toFloat();
    drawPanel(g, bounds, Col::cyan, 7.0f, true, 2.0f);
    drawLabel(g, {modeRect_.getX() + 12, modeRect_.getY(), 70, modeRect_.getHeight()},
              "EDIT", Col::dim, 9.0f, false);
    if (!hintRect_.isEmpty() && hintRect_.getWidth() > 240) {
      drawLabel(g, hintRect_, "DRAG PAINT  //  ALT ERASE  //  2X RESET",
                Col::dim.withAlpha(0.7f), 8.0f, false,
                juce::Justification::centredRight);
    }
  }

  // Track column header strip.
  drawLabel(g, {trackRect_.getX() + 2, trackRect_.getY(), 120, 22}, "TRACKS",
            Col::dim, 8.5f, true);
  drawLabel(g, {trackRect_.getX(), trackRect_.getY(), trackRect_.getWidth() - 2, 22},
            "DBL-CLICK = AUDITION", Col::dim.withAlpha(0.55f), 7.0f, false,
            juce::Justification::centredRight);

  // Bottom deck.
  {
    auto bounds = bottomRect_.toFloat();
    drawPanel(g, bounds, Col::amber, 8.0f, true, 2.0f);
    const int x = bottomRect_.getX() + 12;
    const int y = bottomRect_.getY() + 8;
    drawLabel(g, {x, y, 150, 12}, "MASTER FX", Col::dim, 8.5f, true);
    drawLabel(g, {x + 512, y, 150, 12}, "GENERATOR", Col::dim, 8.5f, true);
    drawLabel(g, {x + 512 + 482, y, 150, 12}, "OUTPUT", Col::dim, 8.5f, true);

    if (!outputTextRect_.isEmpty()) {
      const float peak = processor_.masterPeak();
      const float db = peak > 1.0e-5f ? 20.0f * std::log10(peak) : -120.0f;
      const auto dbText = db <= -119.0f ? juce::String("-inf")
                                        : juce::String(db, 1) + " dB";
      int ty = outputTextRect_.getY() + 2;
      drawLabel(g, outputTextRect_.withY(ty), "ENGINE ONLINE", Col::acid, 8.5f,
                true);
      ty += 15;
      drawLabel(g, outputTextRect_.withY(ty),
                "VOICES  " + juce::String(processor_.activeVoices()) + " / 08",
                Col::text, 8.5f, false);
      ty += 14;
      drawLabel(g, outputTextRect_.withY(ty), "PEAK    " + dbText, Col::text,
                8.5f, false);
      ty += 14;
      drawLabel(g, outputTextRect_.withY(ty),
                "HITS    " +
                    juce::String(static_cast<int>(processor_.engine().droppedHits())) +
                    " DROPPED",
                Col::dim, 8.5f, false);
      ty += 14;
      drawLabel(g, outputTextRect_.withY(ty),
                "PATTERN " + juce::String::charToString(
                                static_cast<juce::juce_wchar>('A' + processor_.displayedPattern())) +
                    "  /  " + juce::String(processor_.patternLength()) + " STEPS",
                Col::dim, 8.5f, false);
      ty += 14;
      drawLabel(g, outputTextRect_.withY(ty),
                juce::String("CLOCK   ") +
                    (processor_.transportPlaying() ? "RUNNING" : "STOPPED"),
                Col::dim, 8.5f, false);
    }
  }
}

void MainComponent::timerCallback() {
  if (++undoPollTicks_ % 4 == 0) {
    processor_.pollUndoCheckpoint();
    updateUndoButtons();
  }
  const uint32_t revision = processor_.editRevision();
  if (revision != lastEditRevision_) {
    lastEditRevision_ = revision;
    grid_.repaint();
    repaint();
  }
  const bool playing = processor_.transportPlaying();
  songButton_.setToggleState(processor_.songs().enabled(),
                             juce::dontSendNotification);
  const int pattern = processor_.displayedPattern();
  const int direction = currentDirection();
  const int scale = currentScale();
  const int length = processor_.patternLength();
  const int selectedTrack = processor_.selectedTrack();

  bool needHeaderRepaint = false;
  if (playing != lastPlaying_) {
    lastPlaying_ = playing;
    playButton_.setButtonText(playing ? "STOP" : "PLAY");
    playButton_.setAccent(playing ? Col::magenta : Col::acid);
    playButton_.setToggleState(playing, juce::dontSendNotification);
    needHeaderRepaint = true;
  }
  if (pattern != lastPattern_) {
    lastPattern_ = pattern;
    for (int i = 0; i < 4; ++i) {
      patternButtons_[static_cast<size_t>(i)]->setToggleState(
          i == pattern, juce::dontSendNotification);
    }
    grid_.repaint();
    needHeaderRepaint = true;
  }
  if (direction != lastDirection_) {
    lastDirection_ = direction;
    directionButton_.setButtonText(directionName(direction));
    needHeaderRepaint = true;
  }
  if (scale != lastScale_) {
    lastScale_ = scale;
    for (int i = 0; i < 5; ++i) {
      scaleButtons_[static_cast<size_t>(i)]->setToggleState(
          i == scale, juce::dontSendNotification);
    }
  }
  if (length != lastLength_) {
    lastLength_ = length;
    grid_.repaint();
    needHeaderRepaint = true;
  }
  if (selectedTrack != lastSelectedTrack_) {
    lastSelectedTrack_ = selectedTrack;
    for (int t = 0; t < kTracks; ++t) {
      trackHeaders_[static_cast<size_t>(t)]->setSelected(t == selectedTrack);
    }
  }

  if (needHeaderRepaint) {
    repaint(headerRect_);
  }
  if (++statusTicks_ >= 5) {
    statusTicks_ = 0;
    for (auto& header : trackHeaders_) {
      header->repaint();
    }
    repaint(headerRect_);
    repaint(bottomRect_);
  }
}

void MainComponent::showSampleEditor() {
  if (sampleWindow_ != nullptr) {
    sampleWindow_->toFront(true);
    return;
  }
  auto safe = juce::Component::SafePointer<MainComponent>(this);
  sampleWindow_ = std::make_unique<SampleEditorWindow>(
      processor_, [safe] {
        juce::MessageManager::callAsync([safe] {
          if (safe != nullptr) {
            safe->sampleWindow_.reset();
          }
        });
      });
}

void MainComponent::showSongEditor() {
  if (songWindow_ != nullptr) {
    songWindow_->toFront(true);
    return;
  }
  auto safe = juce::Component::SafePointer<MainComponent>(this);
  songWindow_ = std::make_unique<SongEditorWindow>(
      processor_, [safe] {
        juce::MessageManager::callAsync([safe] {
          if (safe != nullptr) {
            safe->songWindow_.reset();
          }
        });
      });
}

void MainComponent::showHelp() {
  if (helpWindow_ != nullptr) {
    helpWindow_->toFront(true);
    return;
  }
  auto safe = juce::Component::SafePointer<MainComponent>(this);
  helpWindow_ = std::make_unique<HelpOverlayWindow>([safe] {
    juce::MessageManager::callAsync([safe] {
      if (safe != nullptr) {
        safe->helpWindow_.reset();
      }
    });
  });
}

void MainComponent::showPresetBrowser() {
  if (presetWindow_ != nullptr) {
    presetWindow_->toFront(true);
    return;
  }
  auto safe = juce::Component::SafePointer<MainComponent>(this);
  presetWindow_ = std::make_unique<PresetBrowserWindow>(
      processor_, [safe] {
        juce::MessageManager::callAsync([safe] {
          if (safe != nullptr) {
            safe->presetWindow_.reset();
          }
        });
      });
}

void MainComponent::setEditMode(StepGrid::EditMode mode) {
  editMode_ = mode;
  grid_.setEditMode(mode);
  for (int i = 0; i < 8; ++i) {
    modeButtons_[static_cast<size_t>(i)]->setToggleState(
        static_cast<int>(mode) == i, juce::dontSendNotification);
  }
}

void MainComponent::setPattern(int pattern) {
  processor_.setPatternIndex(pattern);
  updateButtonStates();
  grid_.repaint();
  repaint(headerRect_);
}

void MainComponent::setScale(int scale) {
  processor_.pushUndoState("Scale");
  if (auto* parameter = processor_.state().getParameter("gen_scale")) {
    parameter->setValueNotifyingHost(
        parameter->convertTo0to1(static_cast<float>(scale)));
  }
  for (int i = 0; i < 5; ++i) {
    scaleButtons_[static_cast<size_t>(i)]->setToggleState(
        i == scale, juce::dontSendNotification);
  }
}

int MainComponent::currentScale() const {
  return std::max(0, std::min(4, static_cast<int>(std::lround(
                                     processor_.state()
                                         .getRawParameterValue("gen_scale")
                                         ->load()))));
}

int MainComponent::currentDirection() const {
  return std::max(0, std::min(3, static_cast<int>(std::lround(
                                     processor_.state()
                                         .getRawParameterValue("direction")
                                         ->load()))));
}

void MainComponent::cycleDirection() {
  const int next = (currentDirection() + 1) % 4;
  processor_.pushUndoState("Direction");
  if (auto* parameter = processor_.state().getParameter("direction")) {
    parameter->setValueNotifyingHost(
        parameter->convertTo0to1(static_cast<float>(next)));
  }
  directionButton_.setButtonText(directionName(next));
  repaint(headerRect_);
}

void MainComponent::updateButtonStates() {
  const bool playing = processor_.transportPlaying();
  playButton_.setButtonText(playing ? "STOP" : "PLAY");
  playButton_.setAccent(playing ? Col::magenta : Col::acid);
  playButton_.setToggleState(playing, juce::dontSendNotification);

  const int pattern = processor_.displayedPattern();
  for (int i = 0; i < 4; ++i) {
    patternButtons_[static_cast<size_t>(i)]->setToggleState(
        i == pattern, juce::dontSendNotification);
  }
  for (int i = 0; i < 8; ++i) {
    modeButtons_[static_cast<size_t>(i)]->setToggleState(
        static_cast<int>(editMode_) == i, juce::dontSendNotification);
  }
  const int scale = currentScale();
  for (int i = 0; i < 5; ++i) {
    scaleButtons_[static_cast<size_t>(i)]->setToggleState(
        i == scale, juce::dontSendNotification);
  }
  directionButton_.setButtonText(directionName(currentDirection()));
  songButton_.setToggleState(processor_.songs().enabled(),
                             juce::dontSendNotification);
  lastPattern_ = pattern;
  lastDirection_ = currentDirection();
  lastScale_ = scale;
  lastLength_ = processor_.patternLength();
  lastPlaying_ = playing;
  updateUndoButtons();
}

bool MainComponent::keyPressed(const juce::KeyPress& key) {
  if (acna::brandtheme::handleThemeKey(key)) {
    repaint();
    return true;
  }
  const auto mods = key.getModifiers();
  if (mods.isCommandDown()) {
    const int code = key.getKeyCode();
    const int ch = static_cast<int>(key.getTextCharacter());
    const bool isZ = code == 'Z' || code == 'z' || ch == 26;
    const bool isY = code == 'Y' || code == 'y' || ch == 25;
    const bool isC = code == 'C' || code == 'c' || ch == 3;
    const bool isV = code == 'V' || code == 'v' || ch == 22;
    if (isZ) {
      mods.isShiftDown() ? redoEdit() : undoEdit();
      return true;
    }
    if (isY) {
      redoEdit();
      return true;
    }
    if (isC) {
      copyPatternToClipboard();
      return true;
    }
    if (isV) {
      pastePatternFromClipboard();
      return true;
    }
  }
  if (key == juce::KeyPress::spaceKey) {
    processor_.toggleTransport();
    updateButtonStates();
    repaint(headerRect_);
    return true;
  }
  if (key.getKeyCode() >= juce::KeyPress::F1Key &&
      key.getKeyCode() <= juce::KeyPress::F4Key) {
    setPattern(key.getKeyCode() - juce::KeyPress::F1Key);
    return true;
  }
  if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
    processor_.pushUndoState("Clear step");
    processor_.engine()
        .patterns()
        .step(processor_.currentPattern(), processor_.selectedTrack(),
              processor_.selectedStep())
        .reset();
    grid_.repaint();
    return true;
  }
  const auto character = key.getTextCharacter();
  if (character >= '1' && character <= '8') {
    setEditMode(static_cast<StepGrid::EditMode>(character - '1'));
    return true;
  }
  if (character == 'g' || character == 'G') {
    const float density =
        processor_.state().getRawParameterValue("gen_density")->load();
    processor_.pushUndoState("Generate pattern");
    processor_.generateCurrent(density, currentScale());
    grid_.repaint();
    return true;
  }
  if (character == 'm' || character == 'M') {
    const float amount =
        processor_.state().getRawParameterValue("gen_amount")->load();
    processor_.pushUndoState("Mutate pattern");
    processor_.mutateCurrent(amount, currentScale());
    grid_.repaint();
    return true;
  }
  if (character == 'c' || character == 'C') {
    processor_.pushUndoState("Clear pattern");
    processor_.clearCurrent();
    grid_.repaint();
    return true;
  }
  if (character == 'd' || character == 'D') {
    const int destination = (processor_.currentPattern() + 1) % 4;
    processor_.pushUndoState("Duplicate pattern");
    processor_.copyCurrentTo(destination);
    processor_.setPatternIndex(destination);
    updateButtonStates();
    grid_.repaint();
    repaint();
    return true;
  }
  return false;
}

void MainComponent::undoEdit() {
  if (processor_.undo()) {
    updateButtonStates();
    grid_.repaint();
    repaint();
  }
}

void MainComponent::redoEdit() {
  if (processor_.redo()) {
    updateButtonStates();
    grid_.repaint();
    repaint();
  }
}

void MainComponent::copyPatternToClipboard() {
  patternClipboard_ = processor_.engine().patterns().serialisePattern(
      processor_.currentPattern());
  updateUndoButtons();
}

void MainComponent::pastePatternFromClipboard() {
  if (patternClipboard_.empty()) {
    return;
  }
  processor_.pushUndoState("Paste pattern");
  if (processor_.engine().patterns().deserialisePattern(
          patternClipboard_.data(), patternClipboard_.size(),
          processor_.currentPattern())) {
    grid_.repaint();
    repaint();
  }
  updateButtonStates();
}

void MainComponent::updateUndoButtons() {
  const bool canUndo = processor_.canUndo();
  const bool canRedo = processor_.canRedo();
  if (undoButton_.isEnabled() != canUndo) {
    undoButton_.setEnabled(canUndo);
  }
  if (redoButton_.isEnabled() != canRedo) {
    redoButton_.setEnabled(canRedo);
  }
  undoButton_.setAccent(canUndo ? Col::acid : Col::dim);
  redoButton_.setAccent(canRedo ? Col::acid : Col::dim);
  undoButton_.setTooltip(
      canUndo ? "Undo " + processor_.undoLabel() + "  (Ctrl+Z)" : "Undo");
  redoButton_.setTooltip(
      canRedo ? "Redo " + processor_.redoLabel() + "  (Ctrl+Shift+Z)"
              : "Redo");
  if (pastePatternButton_.isEnabled() != !patternClipboard_.empty()) {
    pastePatternButton_.setEnabled(!patternClipboard_.empty());
  }
  if (copyPatternButton_.isEnabled() != true) {
    copyPatternButton_.setEnabled(true);
  }
}

}  // namespace acna::idm::ui






