# FaoxiAmp

A clean guitar amp simulator plugin (VST3 / AU / Standalone), inspired by
1960s Fender amps, written in C++20/23 with JUCE 8.

![FaoxiAmp interface](docs/faoxiamp_ui.png)

Every DSP block was first prototyped in Python (formulas checked with asserts
and plots), then implemented in C++ and covered by GoogleTest unit tests.

## Signal chain

```
mono in → Gain → Waveshaper (tanh + bias) → DC blocker → 3-band EQ → Cabinet IR → Volume → stereo out
```

| Block | What it does | How |
|---|---|---|
| **Gain** | drives the preamp, from clean to crunch | knob mapped linearly in dB (3.6 dB per step, up to +36 dB), smoothed |
| **Waveshaper** | tube-like soft clipping with even harmonics | biased `tanh`, normalised to unity small-signal gain |
| **DC blocker** | removes the DC offset created by the asymmetric clipping | first-order high-pass (running mean), cutoff 10 Hz |
| **3-band EQ** | Bass / Middle / Treble tone controls | RBJ biquads: low shelf 100 Hz, peak 700 Hz, high shelf 2.5 kHz, ±12 dB |
| **Cabinet** | speaker cabinet simulation | convolution with a 4×10 Jensen P10R impulse response |
| **Volume** | master output level | knob mapped linearly in dB, smoothed |

The input is mono (a guitar): only that channel is processed, then copied to
both outputs, so the stereo image stays perfectly in phase and the expensive
blocks (convolution) run once.

## DSP details

### Gain

The knob position $k \in [0, 10]$ is mapped to dB, then to a linear gain:

$$G_{dB} = 3.6\,k \qquad g = 10^{G_{dB}/20}$$

Each step adds the same 3.6 dB, which sounds even to the ear. Gain changes are
smoothed over 50 ms with a multiplicative ramp (even in dB), so turning the
knob never clicks.

![Gain mapping](prototypes/gain_mapping.png)

### Waveshaper

$$y = \frac{\tanh(x + b) - \tanh(b)}{1 - \tanh^2(b)}, \qquad b = 0.6$$

- the bias $b$ shifts the operating point, so positive and negative half-waves
  clip differently: this asymmetry adds even harmonics, like a tube stage;
- subtracting $\tanh(b)$ keeps silence silent;
- dividing by the slope at 0, $1 - \tanh^2(b)$, keeps small signals at unity gain.

![Saturation curves](prototypes/saturation_curves.png)

### DC blocker

The asymmetric clipping creates a DC offset. It is removed by subtracting a
running mean:

$$m[n] = m[n-1] + \alpha\,(x[n] - m[n-1]) \qquad y[n] = x[n] - m[n] \qquad \alpha = \frac{2\pi f_c}{f_s}$$

With $f_c = 10$ Hz, the time constant is about 16 ms and the lowest guitar note
(82 Hz) is untouched (−0.04 dB at 110 Hz). The filter balances the *areas*, not
the peaks: the asymmetry, and therefore the even harmonics, are kept.

![DC blocker](prototypes/dc_blocker.png)

### 3-band EQ

Three biquads in series, with coefficients from the RBJ *Audio EQ Cookbook*.
The knobs go from 0 to 10 with 5 = flat:

$$G_{dB} = 12 \times \frac{k - 5}{5}$$

The frequencies follow the analysis of the Fender TMB tone stack: mid scoop
area around 600–800 Hz, treble filter starting around 2.4 kHz on the 5F6-A
Bassman. Coefficients are recomputed once per block and written **in place**
(`juce::dsp::IIR::ArrayCoefficients`), so the audio thread never allocates.

![EQ frequency response](prototypes/eq_response.png)

### Cabinet

Convolution (`juce::dsp::Convolution`, zero latency) with the impulse response
of a Fender '65 Super Reverb 4×10 cabinet with Jensen P10R speakers (SM57,
2.5" off-centre), the same speaker configuration as the 5F6-A Bassman. 99.9 %
of the IR energy lies in its first 16 ms, so it is trimmed to 100 ms to save
CPU. The IR is compiled into the plugin (JUCE binary data). JUCE normalises
it to an energy of $0.125^2$ (−18 dB on white noise); since a guitar's energy
sits in the speaker's passband, the actual drop is smaller, and a fixed
+6.5 dB makeup gain keeps the level similar with cab on and off. Cab off
bypasses it with a 50 ms crossfade (the makeup gain ramps over the same 50 ms).

## Parameters

| Parameter | Range | Default |
|---|---|---|
| Gain | 0 to 10 | 5 (+18 dB) |
| Bass / Middle / Treble | 0 to 10 (5 = flat) | 5 |
| Volume | 0 to 10 (−48 to +12 dB, 8 = 0 dB) | 8 |
| Cab | on / off | on |

## Engineering choices

- **Real-time safe audio thread**: no allocation, lock or I/O in
  `processBlock()`. Everything that allocates (filter coefficients objects,
  IR loading) happens in `prepareToPlay()`.
- **No zipper noise**: gain and volume are smoothed; the cabinet bypass is
  crossfaded.
- **Parameters read on the audio thread**, once per block, never pushed from
  the UI thread (no data race).
- **Header-only DSP classes** in a CMake `INTERFACE` library (`faoxiamp_core`)
  shared by the plugin and the tests.
- **24 unit tests** (GoogleTest) checking exact values: gain law, time constant
  of the DC blocker, filter gains at 0 Hz, fs/2 and the bell centre, smoothing,
  per-channel state, state across blocks. Each test was seen failing on a
  deliberately broken implementation before being trusted.

## Building

Requirements: CMake 3.25+, a C++23 compiler (Xcode or Command Line Tools on
macOS). JUCE 8 and GoogleTest are downloaded automatically (CPM) on the first
configure.

```bash
cmake --preset default
cmake --build --preset default
```

With tests:

```bash
cmake --preset default-with-tests
cmake --build --preset default-with-tests
ctest --preset default-with-tests
```

On macOS, the AU and VST3 are copied to `~/Library/Audio/Plug-Ins` after each
build. In Logic Pro, the plugin is under *Audio Units → Faoxi → FaoxiAmp*.

The Python prototypes need NumPy, SciPy, Matplotlib and soundfile:

```bash
python3 -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt
python prototypes/eq.py
```

## Project structure

```
FaoxiAmp/
├── CMakeLists.txt          # plugin target, formats, JUCE download, binary data
├── CMakePresets.json       # build configurations
├── cmake/                  # CPM package manager, compiler warnings
├── faoxiamp_plugin/
│   ├── include/FaoxiAmp/   # DSP classes, processor, editor
│   ├── source/             # implementation
│   └── resources/ir/       # cabinet impulse response
├── prototypes/             # Python prototypes and their plots
└── test/                   # GoogleTest unit tests
```

## Roadmap (V2)

- oversampling, to reduce the aliasing of the waveshaper;
- a modelled Fender tone stack (Yeh & Smith) instead of the 3-band EQ;
- state-variable filters (TPT), more precise at low frequencies in `float`;
- user-loadable impulse responses.

## Credits

- Cabinet impulse response: *Fender '65 Super Reverb 4x10 Jensen P10R* by
  **OutmodedElectronics**, from [TONE3000](https://www.tone3000.com). All rights
  belong to its author.
- Filter coefficients: Robert Bristow-Johnson, *Audio EQ Cookbook*.
- Tone stack analysis: Rob Robinette, *How the TMB Tone Stack Works*;
  D. T. Yeh & J. O. Smith, *Discretization of the '59 Fender Bassman Tone
  Stack* (DAFx-06).
- Built with [JUCE](https://juce.com). Fender is a trademark of its owner; this
  project is not affiliated with or endorsed by Fender.
