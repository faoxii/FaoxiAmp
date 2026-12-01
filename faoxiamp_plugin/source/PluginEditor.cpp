#include "FaoxiAmp/PluginEditor.h"

namespace faoxiamp {
namespace {
// Front-panel colours: black panel, cream lettering, chrome trim.
const juce::Colour tolexColour{0xff1e1e1e};
const juce::Colour panelColour{0xff0c0c0c};
const juce::Colour grilleColour{0xff2c2c30};
const juce::Colour trimColour{0xffc4c4c4};
const juce::Colour letteringColour{0xfff2ead8};
const juce::Colour jewelOnColour{0xffff3b2f};
const juce::Colour jewelOffColour{0xff3a0c09};

juce::Font makeFont(float height, int style = juce::Font::plain) {
  return juce::Font{juce::FontOptions{height, style}};
}

// Amp knobs go from 0 to 10; the output volume is in dB.
bool isAmpKnob(const juce::Slider& slider) {
  return juce::approximatelyEqual(slider.getMinimum(), 0.0) &&
         juce::approximatelyEqual(slider.getMaximum(), 10.0);
}

// Values printed on the skirt: 0..10 for the amp knobs, every 12 dB for the
// output volume.
juce::Array<double> getScaleValues(const juce::Slider& slider) {
  juce::Array<double> values;
  const auto step = isAmpKnob(slider) ? 1.0 : 12.0;
  for (auto value = slider.getMinimum(); value <= slider.getMaximum() + 1e-6;
       value += step) {
    values.add(value);
  }
  return values;
}

// "7" on the amp knobs, "+12" / "0" / "-24" on the volume knob.
juce::String formatScaleValue(double value, bool showSign) {
  const auto rounded = juce::roundToInt(value);
  return (showSign && rounded > 0 ? "+" : "") + juce::String{rounded};
}

// Pebbled tolex: dense light and dark grains of 1 to 2 px, plus a soft
// light-from-above gradient.
void drawTolex(juce::Graphics& g, juce::Rectangle<int> area) {
  g.setColour(tolexColour);
  g.fillRect(area);

  juce::Random random{42};  // fixed seed: the same grain at every redraw
  const auto numGrains = area.getWidth() * area.getHeight() / 3;
  for (int i = 0; i < numGrains; ++i) {
    const auto px =
        static_cast<float>(area.getX() + random.nextInt(area.getWidth()));
    const auto py =
        static_cast<float>(area.getY() + random.nextInt(area.getHeight()));
    const auto size = random.nextFloat() < 0.3f ? 2.f : 1.f;
    const auto isLight = random.nextFloat() < 0.4f;
    g.setColour(isLight ? juce::Colours::white.withAlpha(
                              0.04f + 0.08f * random.nextFloat())
                        : juce::Colours::black.withAlpha(
                              0.25f + 0.4f * random.nextFloat()));
    g.fillRect(px, py, size, size);
  }

  g.setGradientFill(juce::ColourGradient{
      juce::Colours::white.withAlpha(0.06f), 0.f,
      static_cast<float>(area.getY()), juce::Colours::black.withAlpha(0.25f),
      0.f, static_cast<float>(area.getBottom()), false});
  g.fillRect(area);
}

// Grille cloth: a basket weave of light and dark threads, silver flecks, and
// darker edges.
void drawGrille(juce::Graphics& g, juce::Rectangle<int> area) {
  juce::Graphics::ScopedSaveState state{g};
  g.reduceClipRegion(area);
  g.setColour(grilleColour);
  g.fillRect(area);

  // Basket weave: 6 px cells, threads alternating horizontal and vertical.
  constexpr int cell = 6;
  for (int cy = area.getY(); cy < area.getBottom(); cy += cell) {
    for (int cx = area.getX(); cx < area.getRight(); cx += cell) {
      const auto horizontal = ((cx / cell) + (cy / cell)) % 2 == 0;
      const auto fx = static_cast<float>(cx);
      const auto fy = static_cast<float>(cy);
      for (int thread = 0; thread < 3; ++thread) {
        const auto t = static_cast<float>(thread) * 2.f;
        g.setColour(juce::Colours::white.withAlpha(0.13f));
        if (horizontal) {
          g.fillRect(fx, fy + t, static_cast<float>(cell), 1.f);
        } else {
          g.fillRect(fx + t, fy, 1.f, static_cast<float>(cell));
        }
      }
      g.setColour(juce::Colours::black.withAlpha(0.35f));
      g.drawRect(fx, fy, static_cast<float>(cell), static_cast<float>(cell),
                 0.6f);
    }
  }

  // Silver flecks woven into the cloth.
  juce::Random random{7};
  const auto numFlecks = area.getWidth() * area.getHeight() / 40;
  for (int i = 0; i < numFlecks; ++i) {
    g.setColour(juce::Colour{0xffd8d8d8}.withAlpha(
        0.15f + 0.25f * random.nextFloat()));
    g.fillRect(
        static_cast<float>(area.getX() + random.nextInt(area.getWidth())),
        static_cast<float>(area.getY() + random.nextInt(area.getHeight())),
        1.f, 1.f);
  }

  // Darker edges, as if the cloth were stretched over a frame.
  const auto bounds = area.toFloat();
  g.setGradientFill(juce::ColourGradient{
      juce::Colours::transparentBlack, bounds.getCentreX(), bounds.getCentreY(),
      juce::Colours::black.withAlpha(0.55f), bounds.getX(), bounds.getY(),
      true});
  g.fillRect(area);
}
}  // namespace

//==============================================================================
void AmpLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                      int x,
                                      int y,
                                      int width,
                                      int height,
                                      float sliderPosProportional,
                                      float rotaryStartAngle,
                                      float rotaryEndAngle,
                                      juce::Slider& slider) {
  const auto bounds =
      juce::Rectangle<int>{x, y, width, height}.toFloat().reduced(4.f);
  const auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.f;
  const auto centre = bounds.getCentre();
  const auto skirtBounds =
      juce::Rectangle<float>{radius * 2.f, radius * 2.f}.withCentre(centre);
  const auto capRadius = radius * 0.42f;
  const auto angleRange = rotaryEndAngle - rotaryStartAngle;

  // Drop shadow, then the black skirt (lit from above).
  g.setColour(juce::Colours::black.withAlpha(0.7f));
  g.fillEllipse(skirtBounds.translated(0.f, 4.f));
  g.setGradientFill(juce::ColourGradient{
      juce::Colour{0xff2e2e2e}, centre.x, skirtBounds.getY(),
      juce::Colour{0xff050505}, centre.x, skirtBounds.getBottom(), false});
  g.fillEllipse(skirtBounds);
  g.setColour(juce::Colours::white.withAlpha(0.08f));
  g.drawEllipse(skirtBounds.reduced(0.5f), 1.f);

  // Scale printed on the skirt. It turns with the knob: turning clockwise
  // brings the higher numbers to the index mark at 12 o'clock.
  g.setColour(letteringColour);
  g.setFont(makeFont(radius * 0.26f, juce::Font::bold));
  const auto ringRadius = (radius + capRadius) / 2.f + radius * 0.02f;
  for (const auto value : getScaleValues(slider)) {
    const auto proportion =
        static_cast<float>(slider.valueToProportionOfLength(value));
    const auto angle = (sliderPosProportional - proportion) * angleRange;
    juce::Graphics::ScopedSaveState state{g};
    g.addTransform(juce::AffineTransform::rotation(angle, centre.x, centre.y));
    g.drawText(formatScaleValue(value, !isAmpKnob(slider)),
               juce::Rectangle<float>{radius * 0.7f, radius * 0.32f}.withCentre(
                   {centre.x, centre.y - ringRadius}),
               juce::Justification::centred);
  }

  // Chrome cap: vertical gradient plus a soft highlight.
  const auto capBounds =
      juce::Rectangle<float>{capRadius * 2.f, capRadius * 2.f}.withCentre(centre);
  g.setGradientFill(juce::ColourGradient{
      juce::Colour{0xfff4f4f4}, centre.x, capBounds.getY(),
      juce::Colour{0xff5e5e5e}, centre.x, capBounds.getBottom(), false});
  g.fillEllipse(capBounds);
  g.setGradientFill(juce::ColourGradient{
      juce::Colours::white.withAlpha(0.8f), centre.x - capRadius * 0.3f,
      centre.y - capRadius * 0.4f, juce::Colours::white.withAlpha(0.f),
      centre.x, centre.y, true});
  g.fillEllipse(capBounds.reduced(capRadius * 0.15f));
  g.setColour(juce::Colours::black.withAlpha(0.5f));
  g.drawEllipse(capBounds, 1.f);
}

void AmpLookAndFeel::drawToggleButton(juce::Graphics& g,
                                      juce::ToggleButton& button,
                                      bool shouldDrawButtonAsHighlighted,
                                      bool shouldDrawButtonAsDown) {
  juce::ignoreUnused(shouldDrawButtonAsDown);

  const auto bounds = button.getLocalBounds().toFloat();
  const auto diameter = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.6f;
  const auto jewel =
      juce::Rectangle<float>{diameter, diameter}.withCentre(bounds.getCentre());
  const auto isOn = button.getToggleState();

  // Glow around the jewel when it is lit.
  if (isOn) {
    g.setColour(jewelOnColour.withAlpha(0.25f));
    g.fillEllipse(jewel.expanded(diameter * 0.2f));
  }

  const auto baseColour = isOn ? jewelOnColour : jewelOffColour;
  g.setGradientFill(juce::ColourGradient{
      baseColour.brighter(0.6f), jewel.getCentreX(), jewel.getY(),
      baseColour.darker(0.6f), jewel.getCentreX(), jewel.getBottom(), false});
  g.fillEllipse(jewel);

  g.setColour(trimColour);
  g.drawEllipse(jewel, 2.f);

  if (shouldDrawButtonAsHighlighted) {
    g.setColour(juce::Colours::white.withAlpha(0.1f));
    g.fillEllipse(jewel);
  }
}

//==============================================================================
// Not named "processor": AudioProcessorEditor already has a member with
// that name, and the parameter would hide it.
PluginEditor::PluginEditor(PluginProcessor& processorToEdit)
    : AudioProcessorEditor(processorToEdit) {
  setLookAndFeel(&ampLookAndFeel);

  auto& parameters = processorToEdit.getParameterRefs();
  const std::array<juce::RangedAudioParameter*, numKnobs> knobParameters{
      &parameters.gain, &parameters.bass, &parameters.mid, &parameters.treble,
      &parameters.volume};
  const std::array<const char*, numKnobs> knobNames{"GAIN", "BASS", "MIDDLE",
                                                    "TREBLE", "VOLUME"};

  for (size_t i = 0; i < knobs.size(); ++i) {
    setUpKnob(knobs[i], knobNames[i], *knobParameters[i]);
    knobAttachments[i] = std::make_unique<juce::SliderParameterAttachment>(
        *knobParameters[i], knobs[i].slider);
  }

  cabLabel.setText("CAB", juce::dontSendNotification);
  cabLabel.setJustificationType(juce::Justification::centred);
  cabLabel.setFont(makeFont(14.f, juce::Font::bold));
  cabLabel.setColour(juce::Label::textColourId, letteringColour);
  addAndMakeVisible(cabLabel);
  addAndMakeVisible(cabButton);
  cabAttachment = std::make_unique<juce::ButtonParameterAttachment>(
      parameters.cabEnabled, cabButton);

  setSize(780, 380);
}

PluginEditor::~PluginEditor() {
  // The look and feel must not be used by a component after this point.
  setLookAndFeel(nullptr);
}

void PluginEditor::setUpKnob(Knob& knob,
                             const juce::String& name,
                             juce::RangedAudioParameter& parameter) {
  auto& slider = knob.slider;
  slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
  slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  // Shows the exact value in a bubble while dragging.
  slider.setPopupDisplayEnabled(true, true, this);
  // Same travel as an amp knob: 300 degrees.
  slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.1667f,
                             juce::MathConstants<float>::pi * 2.8333f, true);
  // Double-click returns to the default value (5, or 0 dB for the volume).
  slider.setDoubleClickReturnValue(
      true, parameter.convertFrom0to1(parameter.getDefaultValue()));
  addAndMakeVisible(slider);

  knob.label.setText(name, juce::dontSendNotification);
  knob.label.setJustificationType(juce::Justification::centred);
  knob.label.setFont(makeFont(14.f, juce::Font::bold));
  knob.label.setColour(juce::Label::textColourId, letteringColour);
  addAndMakeVisible(knob.label);
}

juce::Rectangle<int> PluginEditor::getPanelBounds() const {
  return getLocalBounds()
      .withTrimmedTop(topTolexHeight)
      .withHeight(panelHeight)
      .reduced(18, 0);
}

juce::Rectangle<int> PluginEditor::getGrilleBounds() const {
  return getLocalBounds()
      .withTrimmedTop(topTolexHeight + panelHeight + 14)
      .reduced(18, 0)
      .withTrimmedBottom(18);
}

void PluginEditor::paint(juce::Graphics& g) {
  g.drawImageAt(background, 0, 0);
}

void PluginEditor::resized() {
  auto panel = getPanelBounds().reduced(16, 0);
  panel.removeFromTop(30);     // room for the index brackets
  panel.removeFromBottom(10);  // keep the labels inside the chrome outline
  const auto columnWidth = panel.getWidth() / (numKnobs + 1);

  for (auto& knob : knobs) {
    auto column = panel.removeFromLeft(columnWidth);
    knob.label.setBounds(column.removeFromBottom(30));
    knob.slider.setBounds(column.withSizeKeepingCentre(104, 104));
  }

  auto cabColumn = panel;
  cabLabel.setBounds(cabColumn.removeFromBottom(30));
  cabButton.setBounds(cabColumn.withSizeKeepingCentre(70, 70));

  renderBackground();
}

void PluginEditor::renderBackground() {
  background = juce::Image{juce::Image::RGB, juce::jmax(1, getWidth()),
                           juce::jmax(1, getHeight()), true};
  juce::Graphics g{background};

  // Cabinet covering everywhere, then the panel and the grille on top.
  drawTolex(g, getLocalBounds());

  // Control panel with a chrome outline.
  const auto panel = getPanelBounds().toFloat();
  g.setColour(panelColour);
  g.fillRoundedRectangle(panel, 6.f);
  g.setColour(trimColour);
  g.drawRoundedRectangle(panel.reduced(5.f), 4.f, 1.5f);

  // Index brackets: a chrome line along the top of the panel, dropping to the
  // 12 o'clock mark above each knob.
  const auto bracketY = panel.getY() + 18.f;
  g.setColour(trimColour);
  g.drawLine(panel.getX() + 14.f, bracketY, panel.getRight() - 14.f, bracketY,
             1.5f);
  for (const auto& knob : knobs) {
    const auto knobBounds = knob.slider.getBounds().toFloat();
    const auto knobTop = knobBounds.getY() + 2.f;
    const auto cx = knobBounds.getCentreX();
    g.drawLine(cx, bracketY, cx, knobTop, 1.5f);
  }

  // Grille cloth, with the plugin name on it.
  const auto grille = getGrilleBounds();
  drawGrille(g, grille);
  g.setColour(juce::Colours::black.withAlpha(0.6f));
  g.drawRect(grille, 2);

  const auto logoArea = grille.toFloat().reduced(28.f, 18.f);
  const auto logoFont = makeFont(46.f, juce::Font::bold | juce::Font::italic);
  g.setFont(logoFont);
  g.setColour(juce::Colours::black.withAlpha(0.7f));
  g.drawText("FaoxiAmp", logoArea.translated(2.f, 3.f),
             juce::Justification::bottomLeft);
  g.setColour(letteringColour);
  g.drawText("FaoxiAmp", logoArea, juce::Justification::bottomLeft);

  g.setFont(makeFont(13.f));
  g.setColour(letteringColour.withAlpha(0.55f));
  g.drawText("Clean guitar amp simulator", logoArea,
             juce::Justification::bottomRight);
}
}  // namespace faoxiamp
