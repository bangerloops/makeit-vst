# Contributing to MAKEIT

Everyone is welcome to contribute and help make **MAKEIT** a better free plugin for music producers!

## How You Can Help
- **DSP (`Source/Dsp/`)**: Improve audio processing, oversampling, CPU usage, and tests (`Tests/DspVerification.cpp`).
- **UI (`Source/PluginEditor.*`)**: Enhance layout, metering, and usability.
- **Presets (`Source/Parameters.h`)**: Add musical factory presets.
- **Builds & Testing**: Help with macOS (VST3/AU), Linux builds, and DAW compatibility reports.

## Pull Request Steps
1. Fork this repo and clone with `--recursive`.
2. Create a branch (`git checkout -b feat/my-change`).
3. Build `MAKEIT_VST3`, `MAKEIT_Standalone`, and `MAKEIT_Tests` to verify everything compiles and passes.
4. Keep audio-thread code real-time safe (no allocations or locks inside `processBlock`).
5. Open a Pull Request describing your improvement.

More producer resources at [bangerloops.com](https://bangerloops.com).
