# MAKEIT — Open-Source VST3 & Standalone Audio Plugin

![MAKEIT VST3 Plugin UI](docs/makeit-ui.jpg)

**MAKEIT** is a free, open-source C++17 / JUCE audio plugin created by **Nouita / [BangerLoops](https://bangerloops.com/makeit)**.

- **Official Page & Free Download:** [bangerloops.com/makeit](https://bangerloops.com/makeit)
- **GitHub Releases (Windows VST3 + Standalone):** [Latest Release](https://github.com/bangerloops/makeit-vst/releases)

Instead of wrestling with technical parameters, producers shape audio directly through **12 musical controls**:
`BRIGHTER` · `WIDER` · `WARMER` · `PUNCHIER` · `FULLER` · `SMOOTHER` · `LOUDER` · `CLEANER` · `DEEPER` · `MORE SPACE` · `MORE PRESENCE` · `TIGHTER`

Includes **7 factory presets** (`Clean & Clear`, `Warm`, `Punchy`, `Wide`, `Smooth`, `Full`, `Natural`) and a standalone DSP test suite (`MAKEIT_Tests`).

## Open to Contributors
Anyone is welcome to contribute DSP enhancements, UI improvements, presets, DAW bug reports, or macOS/Linux builds to help producers everywhere. See [CONTRIBUTING.md](./CONTRIBUTING.md).

## Quick Build

```bash
git clone --recursive https://github.com/bangerloops/makeit-vst.git
cd makeit-vst
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target MAKEIT_VST3 MAKEIT_Standalone MAKEIT_Tests
```

If cloned without `--recursive`, run `git submodule update --init --recursive` first.

## Links
- Official Site: [bangerloops.com](https://bangerloops.com)
- License: GPL-3.0 (compatible with open-source JUCE)
