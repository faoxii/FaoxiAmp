#pragma once

#include <juce_dsp/juce_dsp.h>

#include <BinaryData.h>

namespace faoxiamp {
/** Speaker cabinet simulation: convolution with the IR of a 4x10 Jensen P10R
 *  cabinet (Fender Super Reverb, same speakers as the 5F6-A Bassman),
 *  compiled into the plugin. Cab off = bypass with a crossfade. */
class Cabinet {
public:
  // 99.9 % of the IR energy is in the first 16 ms: 100 ms keeps all of it
  // and saves CPU (the file is 500 ms long).
  static constexpr double maxIrSeconds = 0.1;

  void prepare(double sampleRate, int maxBlockSize, int numChannels) {
    auto spec = juce::dsp::ProcessSpec{
      sampleRate,
      static_cast<juce::uint32>(maxBlockSize),
      static_cast<juce::uint32>(numChannels)
    };

    convolution.prepare(spec);

    // Load the IR  from the plugin binary. JUCE decodes, resamples and prepares it on a
    // background thead

    convolution.loadImpulseResponse(
      BinaryData::super_reverb_4x10_p10r_sm57_wav,
      static_cast<size_t>(BinaryData::super_reverb_4x10_p10r_sm57_wavSize),
      juce::dsp::Convolution::Stereo::no, // mono IR
      juce::dsp::Convolution::Trim::yes, // remove silence at start/end
      static_cast<size_t>(maxIrSeconds * sampleRate), // keep 100ms
      juce::dsp::Convolution::Normalise::yes);  // consistent level

  }

  // Real-time safe.
  void reset() noexcept { convolution.reset(); }

  // Cab on/off. Takes effect in process(): when the bypass state changes,
  // juce::dsp::Convolution crossfades between dry and wet over 50 ms (no click).
  void setEnabled(bool shouldBeEnabled) noexcept { enabled = shouldBeEnabled; }

  // Convolves every channel of the buffer with the IR, in place. Real-time safe.
  void process(juce::AudioBuffer<float>& buffer) noexcept {
    juce::dsp::AudioBlock<float> block{buffer};  // view on the buffer, no copy
    juce::dsp::ProcessContextReplacing<float> context{block};  // output replaces input
    context.isBypassed = !enabled;
    convolution.process(context);
  }

private:
  juce::dsp::Convolution convolution;
  bool enabled = true;  // Cab parameter (on by default)

};
}  // namespace faoxiamp