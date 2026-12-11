# SubForge

A low-end multiband dynamics plugin (AU / VST3 / Standalone) for kick drums, bass guitar and bass synths, built with [JUCE](https://juce.com).

![SubForge UI](docs/screenshot.png)

## Features

- **Three phase-coherent bands**: Sub, Low and Upper, split by 4th-order Linkwitz-Riley crossovers that sum flat.
  - Drag the crossover lines anywhere from 20 Hz to 20 kHz. They can sit right next to each other but never cross.
  - **Shift-drag** moves a line at 1/10 speed for fine placement.
  - **Scroll** over a line to nudge it 1/48 octave per step (1/192 with Shift).
- **Per-band dynamics** (Sub and Low), in the style of an above/below multiband compressor:
  - **Above Thr / Ratio** for downward compression with a soft knee.
  - **Below Thr / Ratio** for upward compression, which brings up tails and sustain. Signal under about -60 dB is never boosted.
  - Attack, release, gain, solo, and a dynamics bypass for each band, plus a meter that shows boost and cut.
- **Sub Harmonics**: adds 2nd and 3rd harmonics of the sub band so it can be heard on small speakers.
- **Mono**: Stereo, **Mono Lows** (Sub and Low bands summed to mono, highs stay stereo) or **Mono Full**.
- **FET compressor**, a model of the classic 1176-style FET limiter:
  - Fixed threshold: drive it with **Input** and make up the level with **Output**.
  - Attack and release knobs run 1–7, with 7 the fastest, like the hardware.
  - Ratio buttons: 4 / 8 / 12 / 20 / ALL (all-buttons mode compresses hardest and adds the most grit).
  - Distortion that grows with gain reduction, program-dependent release, and its own wet/dry mix.
  - Runs on the lows only or on the full signal.
- **Global controls**:
  - Input and Output gain.
  - Mix, with the dry signal phase-aligned to the crossover so blending doesn't thin out the bass.
  - Amount scales all band compression (0–200%).
  - Time scales all band attack and release times.

## Signal flow

Input → crossover (Sub | Low | Upper) → band dynamics + gain → Sub Harmonics → Mono Lows → FET (lows or full) → Mix → Mono Full → Output

## Building (macOS)

You need the Xcode Command Line Tools and CMake 3.22 or newer (`brew install cmake` or `pip install cmake`).

```bash
git clone --recursive https://github.com/kevinoneill571-ux/subforge.git
cd subforge
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The FET compressor comes from [KobDSP](https://github.com/kevinoneill571-ux/KobDSP), a header-only DSP library shared by these plug-ins. CMake uses a `KobDSP` checkout next to this folder if there is one (or `-DKOBDSP_DIR=/path/to/KobDSP`), and otherwise downloads it.

The build copies the AU and VST3 into `~/Library/Audio/Plug-Ins/`. The build targets Apple Silicon (`arm64`) by default. For an Intel or universal build, pass `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`.

### DSP tests

```bash
cmake -S . -B build-test -DCMAKE_BUILD_TYPE=Release -DSUBFORGE_TESTS=ON
cmake --build build-test --target SubForgeTest
./build-test/SubForgeTest_artefacts/Release/SubForgeTest
```

The tests check that the crossover sums flat, including when the lines are touching, and that the band dynamics, upward compression, mono modes, FET ratios and harmonics behave as expected. They also render the UI to `ui.png`.

## License

AGPL-3.0, as required by JUCE's free license. See [LICENSE](LICENSE).

"1176" is a trademark of its respective owner. SubForge is not affiliated with or endorsed by it. The FET stage is an independent model inspired by that style of compressor.
