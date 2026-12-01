#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "FaoxiAmp/PluginProcessor.h"

namespace faoxiamp {

/** Amp front-panel look: black skirted knobs with a chrome cap and the scale
 *  printed on the skirt (it turns with the knob; the value under the index
 *  mark at 12 o'clock is the current one), and a red jewel light for Cab. */
class AmpLookAndFeel : public juce::LookAndFeel_V4 {
public:
  void drawRotarySlider(juce::Graphics&,
                        int x,
                        int y,
                        int width,
                        int height,
                        float sliderPosProportional,
                        float rotaryStartAngle,
                        float rotaryEndAngle,
                        juce::Slider&) override;

  void drawToggleButton(juce::Graphics&,
                        juce::ToggleButton&,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;
};

/** The plugin window: one knob per amp control, plus the Cab switch.
 *  Each control is bound to its parameter by an attachment, so the knobs,
 *  the host automation and the saved state always stay in sync. */
class PluginEditor : public juce::AudioProcessorEditor {
public:
  explicit PluginEditor(PluginProcessor&);
  ~PluginEditor() override;

  void paint(juce::Graphics&) override;
  void resized() override;

private:
  struct Knob {
    juce::Slider slider;
    juce::Label label;
  };

  static constexpr int numKnobs = 5;  // gain, bass, mid, treble, volume
  static constexpr int topTolexHeight = 34;
  static constexpr int panelHeight = 180;

  void setUpKnob(Knob&, const juce::String& name, juce::RangedAudioParameter&);
  [[nodiscard]] juce::Rectangle<int> getPanelBounds() const;
  [[nodiscard]] juce::Rectangle<int> getGrilleBounds() const;

  // The static background (tolex, panel, grille, logo) is drawn once into this
  // image in resized(), so paint() only has to copy it.
  void renderBackground();
  juce::Image background;

  // Declared first, so it is destroyed last (after the controls using it).
  AmpLookAndFeel ampLookAndFeel;

  std::array<Knob, numKnobs> knobs;
  juce::ToggleButton cabButton;
  juce::Label cabLabel;

  // Declared after the controls: members are destroyed in reverse order, so
  // the attachments go away first, while the controls they point to still exist.
  std::array<std::unique_ptr<juce::SliderParameterAttachment>, numKnobs>
      knobAttachments;
  std::unique_ptr<juce::ButtonParameterAttachment> cabAttachment;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};
}  // namespace faoxiamp
