#include "UI/StepGrid.h"

#include <algorithm>
#include <cmath>

#include "Core/IdmTypes.h"
#include "Core/Pattern.h"
#include "Plugin/PluginProcessor.h"
#include "UI/Theme.h"

namespace acna::idm::ui {

StepGrid::StepGrid(AcnaIdmAudioProcessor& processor) : processor_(processor) {
  setOpaque(false);
  setMouseCursor(juce::MouseCursor::PointingHandCursor);
  startTimerHz(30);
}

void StepGrid::timerCallback() {
  const int playhead = processor_.engine().sequencer().playhead();
  if (playhead != lastPlayhead_) {
    lastPlayhead_ = playhead;
    repaint();
  }
}

StepGrid::Cell StepGrid::cellAt(juce::Point<int> position) const {
  Cell cell;
  const float x = static_cast<float>(position.x);
  const float y = static_cast<float>(position.y);
  if (x < 0.0f || x >= static_cast<float>(getWidth()) ||
      y < rulerHeight_ || y >= static_cast<float>(getHeight()) ||
      cellWidth_ <= 0.0f || rowHeight_ <= 0.0f) {
    return cell;
  }
  const int step = static_cast<int>(x / cellWidth_);
  const int track = static_cast<int>((y - rulerHeight_) / rowHeight_);
  if (step < 0 || step >= visibleSteps_ || track < 0 || track >= kTracks) {
    return cell;
  }
  cell.track = track;
  cell.step = step;
  cell.bounds = {static_cast<float>(step) * cellWidth_ + 1.5f,
                 rulerHeight_ + static_cast<float>(track) * rowHeight_ + 2.0f,
                 cellWidth_ - 3.0f, rowHeight_ - 4.0f};
  return cell;
}

void StepGrid::paint(juce::Graphics& g) {
  const auto bounds = getLocalBounds().toFloat();
  fillChamfer(g, bounds, Col::panel, 8.0f);
  strokeChamfer(g, bounds, Col::line, 8.0f, 1.0f);

  rulerHeight_ = 22.0f;
  const int pattern = processor_.currentPattern();
  const int length = processor_.engine().patterns().length(pattern);
  visibleSteps_ = length > 16 ? 32 : 16;
  cellWidth_ = static_cast<float>(getWidth()) / static_cast<float>(visibleSteps_);
  rowHeight_ = (static_cast<float>(getHeight()) - rulerHeight_) /
               static_cast<float>(kTracks);
  if (cellWidth_ <= 0.0f || rowHeight_ <= 0.0f) {
    return;
  }

  const int playhead = processor_.engine().sequencer().playhead();
  const int selectedTrack = processor_.selectedTrack();
  const int selectedStep = processor_.selectedStep();

  // Row backgrounds.
  for (int t = 0; t < kTracks; ++t) {
    const float top = rulerHeight_ + t * rowHeight_;
    g.setColour(t == selectedTrack ? trackColour(t).withAlpha(0.055f)
                                   : (t % 2 == 0 ? Col::panel2.withAlpha(0.55f)
                                                 : Col::panel.withAlpha(0.15f)));
    g.fillRect(0.0f, top, static_cast<float>(getWidth()), rowHeight_);
    g.setColour(Col::line.withAlpha(0.55f));
    g.fillRect(0.0f, top + rowHeight_ - 1.0f, static_cast<float>(getWidth()), 1.0f);
  }

  // Playhead column wash.
  if (playhead >= 0) {
    g.setColour(Col::white.withAlpha(0.045f));
    g.fillRect(static_cast<float>(playhead) * cellWidth_, rulerHeight_, cellWidth_,
               static_cast<float>(getHeight()) - rulerHeight_);
  }

  // Steps.
  for (int t = 0; t < kTracks; ++t) {
    for (int s = 0; s < visibleSteps_; ++s) {
      Cell cell;
      cell.track = t;
      cell.step = s;
      cell.bounds = {static_cast<float>(s) * cellWidth_ + 1.5f,
                     rulerHeight_ + static_cast<float>(t) * rowHeight_ + 2.0f,
                     cellWidth_ - 3.0f, rowHeight_ - 4.0f};
      paintStep(g, cell, pattern, length, playhead, s == playhead);
    }
  }

  // Disabled region past the pattern length.
  if (length < visibleSteps_) {
    const float x = static_cast<float>(length) * cellWidth_;
    g.setColour(Col::bg.withAlpha(0.55f));
    g.fillRect(x, rulerHeight_, static_cast<float>(getWidth()) - x,
               static_cast<float>(getHeight()) - rulerHeight_);
    g.setColour(Col::lineBright.withAlpha(0.35f));
    for (float hatch = x; hatch < static_cast<float>(getWidth()); hatch += 9.0f) {
      g.drawLine(hatch, rulerHeight_, hatch + 20.0f,
                 static_cast<float>(getHeight()), 1.0f);
    }
    g.setColour(Col::dim.withAlpha(0.5f));
    g.drawLine(x, rulerHeight_, x, static_cast<float>(getHeight()), 1.0f);
  }

  // Selection / hover outlines.
  if (selectedTrack >= 0 && selectedStep >= 0 && selectedStep < visibleSteps_) {
    juce::Rectangle<float> r(static_cast<float>(selectedStep) * cellWidth_ + 1.5f,
                             rulerHeight_ + selectedTrack * rowHeight_ + 2.0f,
                             cellWidth_ - 3.0f, rowHeight_ - 4.0f);
    g.setColour(Col::text.withAlpha(0.78f));
    g.drawRoundedRectangle(r, 3.0f, 1.2f);
  }
  if (hover_.track >= 0 && hover_.step >= 0 &&
      !(hover_.track == selectedTrack && hover_.step == selectedStep)) {
    g.setColour(Col::white.withAlpha(0.32f));
    g.drawRoundedRectangle(hover_.bounds, 3.0f, 1.0f);
  }

  paintRuler(g, length, playhead, rulerHeight_, cellWidth_);
}

void StepGrid::paintStep(juce::Graphics& g, const Cell& cell, int pattern,
                         int length, int playhead, bool activeColumn) {
  const auto& st = processor_.engine().patterns().step(pattern, cell.track,
                                                       cell.step);
  const bool on = st.on.load(std::memory_order_relaxed);
  const bool inRange = cell.step < length;
  const auto accent = trackColour(cell.track);
  const float velocity = st.velocity.load(std::memory_order_relaxed);
  const float probability = st.probability.load(std::memory_order_relaxed);
  const int ratchet = st.ratchet.load(std::memory_order_relaxed);
  const int note = st.note.load(std::memory_order_relaxed);
  const float lock = st.lock.load(std::memory_order_relaxed);
  auto r = cell.bounds;

  if (!inRange) {
    return;
  }

  if (on) {
    juce::ColourGradient grad(accent.withAlpha(0.24f + 0.5f * velocity),
                              r.getTopLeft(),
                              accent.withAlpha(0.10f + 0.34f * velocity),
                              r.getBottomLeft(), false);
    juce::Path p;
    p.addRoundedRectangle(r, 3.0f);
    g.setGradientFill(grad);
    g.fillPath(p);
    g.setColour(accent.withAlpha(0.5f + 0.4f * velocity));
    g.drawRoundedRectangle(r, 3.0f, velocity > 0.88f ? 1.6f : 1.0f);
    if (velocity > 0.9f) {
      g.setColour(Col::white.withAlpha(0.5f));
      g.fillRect(r.getX() + 3.0f, r.getY() + 2.0f, r.getWidth() - 6.0f, 1.5f);
    }
    // Velocity bar along the bottom edge.
    g.setColour(accent.withAlpha(0.85f));
    g.fillRect(r.getX() + 2.0f,
               r.getBottom() - 4.0f,
               (r.getWidth() - 4.0f) * std::max(0.06f, velocity), 2.0f);
  } else {
    g.setColour(accent.withAlpha(0.055f));
    juce::Path p;
    p.addRoundedRectangle(r, 3.0f);
    g.fillPath(p);
    g.setColour(Col::lineBright.withAlpha(0.5f));
    g.drawRoundedRectangle(r, 3.0f, 1.0f);
  }

  if (on) {
    // Probability marker.
    if (probability < 0.999f) {
      const float alpha = 0.25f + 0.7f * probability;
      g.setColour(Col::white.withAlpha(alpha));
      const float dotX = r.getRight() - 5.0f;
      const float dotY = r.getY() + 5.0f;
      g.fillEllipse(dotX - 1.8f, dotY - 1.8f, 3.6f, 3.6f);
      g.setColour(Col::bg.withAlpha(alpha));
      g.fillEllipse(dotX - 0.9f, dotY - 0.9f, 1.8f, 1.8f);
    }
    // Ratchet ticks.
    for (int i = 1; i < ratchet; ++i) {
      const float x = r.getCentreX() + (i - 1) * 4.0f - (ratchet - 2) * 2.0f;
      g.setColour(Col::acid.withAlpha(0.9f));
      g.fillRect(x - 0.75f, r.getY() + 2.0f, 1.5f, 4.0f);
    }
    // P-lock marker.
    if (lock >= 0.0f) {
      g.setColour(Col::cyan.withAlpha(0.95f));
      g.fillRect(r.getRight() - 5.0f, r.getBottom() - 9.0f, 1.5f, 5.0f);
    }
    // Slice index for sampler tracks, note name for melodic/pitched tracks.
    const bool sampler =
        processor_.trackEngine(cell.track) ==
        static_cast<int>(EngineKind::Sampler);
    if (sampler) {
      const int slice = st.slice.load(std::memory_order_relaxed);
      g.setColour(Col::bg.withAlpha(velocity > 0.55f ? 0.9f : 0.7f));
      g.setFont(mono(8.0f, true));
      g.drawText("S" + juce::String(slice + 1).paddedLeft('0', 2),
                 r.reduced(1.0f).withTrimmedBottom(4.0f),
                 juce::Justification::centred, false);
    } else if ((cell.track >= 4 || note != 0) && rowHeight_ > 22.0f) {
      const int midi = processor_.trackRootNote(cell.track) + note;
      const auto text = noteName(midi);
      g.setColour(Col::bg.withAlpha(velocity > 0.55f ? 0.9f : 0.7f));
      g.setFont(mono(8.0f, true));
      g.drawText(text, r.reduced(1.0f).withTrimmedBottom(4.0f),
                 juce::Justification::centred, false);
    }
  }

  if (activeColumn && inRange) {
    g.setColour(Col::white.withAlpha(0.10f));
    g.drawRoundedRectangle(r, 3.0f, 1.0f);
  }
}

void StepGrid::paintRuler(juce::Graphics& g, int length, int playhead,
                          float rulerHeight, float cellWidth) {
  juce::Rectangle<float> ruler(0.0f, 0.0f, static_cast<float>(getWidth()),
                               rulerHeight);
  g.setColour(Col::panel2);
  g.fillRect(ruler);
  g.setColour(Col::line);
  g.fillRect(0.0f, rulerHeight - 1.0f, static_cast<float>(getWidth()), 1.0f);

  for (int s = 0; s < visibleSteps_; s += 4) {
    const float x = static_cast<float>(s) * cellWidth;
    g.setColour(s % 16 == 0 ? Col::lineBright : Col::line);
    g.fillRect(x, rulerHeight - (s % 16 == 0 ? 9.0f : 5.0f), 1.0f,
               s % 16 == 0 ? 9.0f : 5.0f);
    g.setColour(s < length ? Col::dim : Col::dim.withAlpha(0.35f));
    g.setFont(mono(8.0f, s % 16 == 0));
    g.drawText(juce::String(s + 1).paddedLeft('0', 2), static_cast<int>(x) + 2,
               2, static_cast<int>(cellWidth) * 4 - 4, 11,
               juce::Justification::centredLeft, false);
  }

  g.setColour(Col::acid.withAlpha(0.8f));
  g.fillRect(0.0f, 0.0f, static_cast<float>(getWidth()), 1.0f);

  if (playhead >= 0 && playhead < visibleSteps_) {
    const float x = static_cast<float>(playhead) * cellWidth;
    g.setColour(Col::white.withAlpha(0.9f));
    juce::Path tri;
    tri.startNewSubPath(x + cellWidth * 0.5f - 4.0f, 1.0f);
    tri.lineTo(x + cellWidth * 0.5f + 4.0f, 1.0f);
    tri.lineTo(x + cellWidth * 0.5f, 7.0f);
    tri.closeSubPath();
    g.fillPath(tri);
    g.fillRect(x, 7.0f, 1.5f, rulerHeight - 7.0f);
  }
}

void StepGrid::applyEdit(const Cell& cell, float yNormalised) {
  if (cell.track < 0 || cell.step < 0) {
    return;
  }
  const float y = std::max(0.0f, std::min(1.0f, yNormalised));
  auto& st = processor_.engine().patterns().step(processor_.currentPattern(),
                                                 cell.track, cell.step);
  switch (mode_) {
    case EditMode::Trigger:
      st.on.store(paintingOn_, std::memory_order_relaxed);
      if (paintingOn_ && st.velocity.load() < 0.35f) {
        st.velocity.store(0.8f, std::memory_order_relaxed);
      }
      break;
    case EditMode::Velocity:
      st.on.store(true, std::memory_order_relaxed);
      st.velocity.store(std::max(0.05f, y), std::memory_order_relaxed);
      break;
    case EditMode::Probability:
      st.on.store(true, std::memory_order_relaxed);
      st.probability.store(y, std::memory_order_relaxed);
      break;
    case EditMode::Ratchet:
      st.on.store(true, std::memory_order_relaxed);
      st.ratchet.store(1 + static_cast<int>((1.0f - y) * 3.999f),
                       std::memory_order_relaxed);
      break;
    case EditMode::Note:
      st.on.store(true, std::memory_order_relaxed);
      st.note.store(static_cast<int>(std::lround((y - 0.5f) * 24.0f)),
                    std::memory_order_relaxed);
      break;
    case EditMode::Gate:
      st.on.store(true, std::memory_order_relaxed);
      st.gate.store(0.2f + y * 2.8f, std::memory_order_relaxed);
      break;
    case EditMode::Lock:
      st.on.store(true, std::memory_order_relaxed);
      st.lock.store(y < 0.07f ? -1.0f : y, std::memory_order_relaxed);
      break;
    case EditMode::Slice:
      st.on.store(true, std::memory_order_relaxed);
      st.slice.store(static_cast<int>(std::lround((1.0f - y) * 63.0f)),
                     std::memory_order_relaxed);
      break;
  }
  processor_.setSelectedTrack(cell.track);
  processor_.setSelectedStep(cell.step);
  repaint();
}

void StepGrid::clearStep(const Cell& cell) {
  if (cell.track < 0 || cell.step < 0) {
    return;
  }
  processor_.engine().patterns().step(processor_.currentPattern(), cell.track,
                                      cell.step)
      .reset();
  processor_.setSelectedTrack(cell.track);
  processor_.setSelectedStep(cell.step);
  repaint();
}

void StepGrid::mouseDown(const juce::MouseEvent& event) {
  const Cell cell = cellAt(event.getPosition());
  if (cell.track < 0) {
    return;
  }
  processor_.setSelectedTrack(cell.track);
  processor_.setSelectedStep(cell.step);
  if (onStepSelected) {
    onStepSelected(cell.track, cell.step);
  }
  if (onEditStart) {
    onEditStart();
  }

  if (event.mods.isPopupMenu() || event.mods.isAltDown()) {
    clearStep(cell);
    return;
  }

  dragging_ = true;
  paintCell_ = cell;
  if (mode_ == EditMode::Trigger) {
    const bool currentlyOn =
        processor_.engine()
            .patterns()
            .step(processor_.currentPattern(), cell.track, cell.step)
            .on.load();
    paintingOn_ = !currentlyOn;
  } else {
    paintingOn_ = true;
  }

  const float norm = 1.0f - (static_cast<float>(event.y) - cell.bounds.getY()) /
                                 std::max(1.0f, cell.bounds.getHeight());
  applyEdit(cell, norm);
}

void StepGrid::mouseDrag(const juce::MouseEvent& event) {
  if (!dragging_) {
    return;
  }
  const Cell cell = cellAt(event.getPosition());
  if (cell.track < 0) {
    return;
  }
  paintCell_ = cell;
  processor_.setSelectedTrack(cell.track);
  processor_.setSelectedStep(cell.step);
  const float norm = 1.0f - (static_cast<float>(event.y) - cell.bounds.getY()) /
                                 std::max(1.0f, cell.bounds.getHeight());
  applyEdit(cell, norm);
}

void StepGrid::mouseUp(const juce::MouseEvent&) {
  dragging_ = false;
  paintCell_ = {};
}

void StepGrid::mouseMove(const juce::MouseEvent& event) {
  const Cell cell = cellAt(event.getPosition());
  if (cell.track != hover_.track || cell.step != hover_.step) {
    hover_ = cell;
    repaint();
  }
}

void StepGrid::mouseExit(const juce::MouseEvent&) {
  if (hover_.track >= 0) {
    hover_ = {};
    repaint();
  }
}

void StepGrid::mouseDoubleClick(const juce::MouseEvent& event) {
  const Cell cell = cellAt(event.getPosition());
  if (cell.track >= 0) {
    if (onEditStart) {
      onEditStart();
    }
    clearStep(cell);
  }
}

}  // namespace acna::idm::ui

