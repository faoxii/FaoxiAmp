#include <FaoxiAmp/ThreeBandEq.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

namespace faoxiamp {

constexpr double testSampleRate = 48000.0;

// Linear gain of a full boost (knob at 10), about 3.98 for 12 dB.
// Computed with std::pow, not with the code under test (juce::Decibels).
const float fullBoostGain = std::pow(10.f, ThreeBandEq::maxEqDb / 20.f);

// Catches: wrong coefficients at flat settings (e.g. dB passed as a gain factor,
// which gives a factor of 0 and NaN output).
TEST(ThreeBandEq, FlatAtFiveLeavesSignalUnchanged) {
  ThreeBandEq eq;
  eq.prepare(testSampleRate, 1);
  eq.setKnobs(5.f, 5.f, 5.f);

  constexpr int numSamples = 512;
  juce::AudioBuffer<float> buffer{1, numSamples};
  const float omega = juce::MathConstants<float>::twoPi * 440.f /
                      static_cast<float>(testSampleRate);
  for (int i = 0; i < numSamples; ++i) {
    buffer.setSample(0, i, std::sin(omega * static_cast<float>(i)));
  }
  const auto originalBuffer = buffer;

  eq.process(buffer);

  float maxError = 0.f;
  for (int i = 0; i < numSamples; ++i) {
    maxError = std::max(maxError, std::abs(buffer.getSample(0, i) -
                                           originalBuffer.getSample(0, i)));
  }
  // Float rounding in 3 cascaded biquads: about 1e-5 (-96 dB), inaudible.
  EXPECT_LT(maxError, 1e-4f);
}

// Catches: wrong gain conversion for Bass (dB passed as a factor, inverted
// knob...). The DC gain of a low shelf does not depend on its frequency or Q.
TEST(ThreeBandEq, BassAtTenBoostsDc) {
  ThreeBandEq eq;
  eq.prepare(testSampleRate, 1);
  eq.setKnobs(10.f, 5.f, 5.f);

  // One second of constant input: the filter has long settled at the end.
  const int numSamples = static_cast<int>(testSampleRate);
  juce::AudioBuffer<float> buffer{1, numSamples};
  for (int i = 0; i < numSamples; ++i) {
    buffer.setSample(0, i, 1.f);
  }

  eq.process(buffer);

  // Low-frequency biquads lose precision in float (poles very close to z = 1):
  // about 0.05 % here (0.005 dB), inaudible.
  EXPECT_NEAR(buffer.getSample(0, numSamples - 1), fullBoostGain, 0.01f);
}

// Catches: wrong gain conversion for Treble, or treble wired to the wrong band.
// An alternating +1/-1 signal is the highest possible frequency (fs/2).
TEST(ThreeBandEq, TrebleAtTenBoostsNyquist) {
  ThreeBandEq eq;
  eq.prepare(testSampleRate, 1);
  eq.setKnobs(5.f, 5.f, 10.f);

  const int numSamples = static_cast<int>(testSampleRate);
  juce::AudioBuffer<float> buffer{1, numSamples};
  for (int i = 0; i < numSamples; ++i) {
    buffer.setSample(0, i, (i % 2 == 0) ? 1.f : -1.f);
  }

  eq.process(buffer);

  EXPECT_NEAR(std::abs(buffer.getSample(0, numSamples - 1)), fullBoostGain,
              1e-3f);
}

// Catches: wrong centre frequency or wrong peak gain for Mid.
TEST(ThreeBandEq, MidAtTenBoostsCentreFrequency) {
  ThreeBandEq eq;
  eq.prepare(testSampleRate, 1);
  eq.setKnobs(5.f, 10.f, 5.f);

  constexpr float inputAmplitude = 0.1f;
  const int numSamples = static_cast<int>(testSampleRate);
  juce::AudioBuffer<float> buffer{1, numSamples};
  const float omega = juce::MathConstants<float>::twoPi *
                      ThreeBandEq::midFrequencyHz /
                      static_cast<float>(testSampleRate);
  for (int i = 0; i < numSamples; ++i) {
    buffer.setSample(0, i,
                     inputAmplitude * std::sin(omega * static_cast<float>(i)));
  }

  eq.process(buffer);

  // Peak over the last two periods (steady state). Sampling the peak is off by
  // at most about 0.1 %, well inside the tolerance.
  const int periodSamples =
      static_cast<int>(testSampleRate / ThreeBandEq::midFrequencyHz);
  float measuredAmplitude = 0.f;
  for (int i = numSamples - 2 * periodSamples; i < numSamples; ++i) {
    measuredAmplitude =
        std::max(measuredAmplitude, std::abs(buffer.getSample(0, i)));
  }

  EXPECT_NEAR(measuredAmplitude, inputAmplitude * fullBoostGain, 1e-3f);
}

}  // namespace faoxiamp