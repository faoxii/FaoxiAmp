#pragma once

#include <juce_dsp/juce_dsp.h>

#include <BinaryData.h>

#include "FaoxiAmp/SmoothedGain.h"

namespace faoxiamp {
/** Speaker cabinet simulation: convolution with the IR of a 4x10 Jensen P10R
 *  cabinet (Fender Super Reverb, same speakers as the 5F6-A Bassman),
 *  compiled into the plugin. Cab off = bypass with a crossfade. */
class Cabinet {
public:
  // 99.9 % of the IR energy is in the first 16 ms: 100 ms keeps all of it
  // and saves CPU (the file is 500 ms long).
  static constexpr double maxIrSeconds = 0.1;

  // Normalise::yes scales the IR to an energy of 0.125^2 (-18 dB on white
  // noise). A guitar loses less, since its energy sits in the speaker's
  // passband: measured about -6.5 dB on the peak meter. This fixed gain
  // restores the level with cab on.
  static constexpr float makeupGainDb = 6.5f;

  void prepare(double sampleRate, int maxBlockSize, int numChannels) {
    auto spec = juce::dsp::ProcessSpec{
      sampleRate,
      static_cast<juce::uint32>(maxBlockSize),
      static_cast<juce::uint32>(numChannels)
    };

    convolution.prepare(spec);

    // Load the IR from the plugin binary. JUCE decodes, resamples and
    // prepares it on a background thread.
    convolution.loadImpulseResponse(
      BinaryData::super_reverb_4x10_p10r_sm57_wav,
      static_cast<size_t>(BinaryData::super_reverb_4x10_p10r_sm57_wavSize),
      juce::dsp::Convolution::Stereo::no,              // mono IR
      juce::dsp::Convolution::Trim::yes,               // remove silence at start/end
      static_cast<size_t>(maxIrSeconds * sampleRate),  // keep 100 ms
      juce::dsp::Convolution::Normalise::yes);         // consistent level

    makeupGain.prepare(sampleRate);
    makeupGain.setGainDecibels(enabled ? makeupGainDb : 0.f);
  }

  // Real-time safe.
  void reset() noexcept { convolution.reset(); }

  // Cab on/off. Takes effect in process(): when the bypass state changes,
  // juce::dsp::Convolution crossfades between dry and wet over 50 ms, and the
  // makeup gain ramps over the same 50 ms (no click, no level jump).
  void setEnabled(bool shouldBeEnabled) noexcept {
    enabled = shouldBeEnabled;
    makeupGain.setGainDecibels(enabled ? makeupGainDb : 0.f);
  }

  // Convolves every channel of the buffer with the IR, in place. Real-time safe.
  void process(juce::AudioBuffer<float>& buffer) noexcept {
    juce::dsp::AudioBlock<float> block{buffer};                // view on the buffer, no copy
    juce::dsp::ProcessContextReplacing<float> context{block};  // output replaces input
    context.isBypassed = !enabled;
    convolution.process(context);
    makeupGain.process(buffer);
  }

private:
  juce::dsp::Convolution convolution;
  SmoothedGain makeupGain;
  bool enabled = true;  // Cab parameter (on by default)
};
}  // namespace faoxiamp
