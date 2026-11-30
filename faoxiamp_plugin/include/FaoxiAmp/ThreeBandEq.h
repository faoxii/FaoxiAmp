#pragma once

#include <array>
#include <vector>

#include <juce_dsp/juce_dsp.h>

namespace faoxiamp {
/** Amp-style 3-band EQ: Bass (low shelf), Mid (peak) and Treble (high shelf)
 *  biquads in series. Knobs go from 0 to 10, 5 = flat.
 *  Frequencies follow the Fender tone stack: mid scoop area around 700 Hz,
 *  treble filter around 2.5 kHz. */
class ThreeBandEq {
public:
  static constexpr float maxEqDb = 12.0f;

  static constexpr float bassFrequencyHz = 100.0f;
  static constexpr float bassQ = 1.f / juce::MathConstants<float>::sqrt2;

  static constexpr float midFrequencyHz = 700.0f;
  static constexpr float midQ = 0.7f;  // wide bell (about 2 octaves)

  static constexpr float trebleFrequencyHz = 2500.0f;
  static constexpr float trebleQ = 1.f / juce::MathConstants<float>::sqrt2;

  [[nodiscard]] static float knobToDb(float knob) noexcept {
    return maxEqDb * (knob - 5.f) / 5.f;
  }

  void prepare(double newSampleRate, int numChannels) {
    sampleRate = newSampleRate;

    // Flat coefficients (gain factor 1 = 0 dB); setKnobs() overwrites them in place.
    using ArrayCoefficients = juce::dsp::IIR::ArrayCoefficients<float>;
    using Coefficients = juce::dsp::IIR::Coefficients<float>;

    coefficients[bass] = new Coefficients(ArrayCoefficients::makeLowShelf(
        sampleRate, bassFrequencyHz, bassQ, 1.f));
    coefficients[mid] = new Coefficients(ArrayCoefficients::makePeakFilter(
        sampleRate, midFrequencyHz, midQ, 1.f));
    coefficients[treble] = new Coefficients(ArrayCoefficients::makeHighShelf(
        sampleRate, trebleFrequencyHz, trebleQ, 1.f));

    // One set of 3 filters per channel, each one pointing to the shared
    // coefficients of its band (settings shared, memory separate).
    filters.resize(static_cast<size_t>(numChannels));
    for (auto& channelFilters : filters) {
      for (size_t band = 0; band < numBands; ++band) {
        channelFilters[band].coefficients = coefficients[band];
      }
    }

    reset();
  }


  // Clears the memory of every filter.
  // Real-time safe.
  void reset() noexcept {
    for (auto& channelFilters : filters) {
      for (auto& filter : channelFilters) {
        filter.reset();
      }
    }
  }

  void setKnobs(float bassKnob, float midKnob, float trebleKnob) noexcept {
    using ArrayCoefficients = juce::dsp::IIR::ArrayCoefficients<float>;

    // Knob (0..10) -> dB -> linear gain factor.
    const auto bassGain = juce::Decibels::decibelsToGain(knobToDb(bassKnob));
    const auto midGain = juce::Decibels::decibelsToGain(knobToDb(midKnob));
    const auto trebleGain = juce::Decibels::decibelsToGain(knobToDb(trebleKnob));


    *coefficients[bass] = ArrayCoefficients::makeLowShelf(
    sampleRate, bassFrequencyHz, bassQ, bassGain);
    *coefficients[mid] = ArrayCoefficients::makePeakFilter(
       sampleRate, midFrequencyHz, midQ, midGain);

    *coefficients[treble] = ArrayCoefficients::makeHighShelf(
        sampleRate, trebleFrequencyHz, trebleQ, trebleGain);
  }

  // Filters every channel of the buffer in place, Bass then Mid then Treble. Real-time safe.
  void process(juce::AudioBuffer<float>& buffer) noexcept {
    jassert(static_cast<size_t>(buffer.getNumChannels()) <= filters.size());
    const auto numChannels = buffer.getNumChannels();
    const auto numSamples = buffer.getNumSamples();

    //each channel has its own filters (own memory).
    for (int channel = 0; channel < numChannels; ++channel) {
      auto* samples = buffer.getWritePointer(channel);
      auto& channelFilters = filters[static_cast<size_t>(channel)];

      // Process samples sequentially through the 3 biquads (Bass -> Mid -> Treble)
      for (int i = 0; i < numSamples; ++i) {
        auto sample = samples[i];
        sample = channelFilters[bass].processSample(sample);
        sample = channelFilters[mid].processSample(sample);
        sample = channelFilters[treble].processSample(sample);
        samples[i] = sample;
      }
    }
  }




private:
  enum Band : size_t { bass, mid, treble, numBands };
  std::array<juce::dsp::IIR::Coefficients<float>::Ptr, numBands> coefficients;
  std::vector<std::array<juce::dsp::IIR::Filter<float>, numBands>> filters;
  // Overwritten in prepare(). The default is only a plausible value, so that
  // coefficients stay valid (no division by zero) if prepare() was not called.
  double sampleRate = 44100.0;
};
}  // namespace faoxiamp