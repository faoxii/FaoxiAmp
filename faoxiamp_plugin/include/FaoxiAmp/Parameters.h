#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace faoxiamp {
/** Output volume knob (0 to 10) to dB, like an amp's master volume:
 *  6 dB per step, from -48 dB at 0 to +12 dB at 10. 8 = unity gain (0 dB). */
[[nodiscard]] constexpr float volumeKnobToDb(float knob) noexcept {
  return -48.f + 6.f * knob;
}

/** All the user-facing parameters of the plugin (see the spec in README.md).
 *  They are created once, registered in the processor, and accessed through
 *  these references. */
struct Parameters {
  explicit Parameters(juce::AudioProcessor&);

  juce::AudioParameterFloat& gain;     // preamp drive knob, 0 to 10
  juce::AudioParameterFloat& bass;     // tone knob, 0 to 10 (5 = flat)
  juce::AudioParameterFloat& mid;      // tone knob, 0 to 10 (5 = flat)
  juce::AudioParameterFloat& treble;   // tone knob, 0 to 10 (5 = flat)
  juce::AudioParameterFloat& volume;   // master volume knob, 0 to 10 (8 = 0 dB)
  juce::AudioParameterBool& cabEnabled;  // cabinet IR on/off

  JUCE_DECLARE_NON_COPYABLE(Parameters)
  JUCE_DECLARE_NON_MOVEABLE(Parameters)
};
}  // namespace faoxiamp
