# UkeIt — Cook Islands Ukulele Plugin & Web Audio Studio

**UkeIt** is a real-time C++17 / JUCE 8 virtual instrument (`VST3`, `AU`, `Standalone`) and HTML5 Web Audio Studio by **Kavea Musik**, featuring a Cook Islands (*Kūki ‘Āirani*) strumming engine, Karplus-Strong waveguide synthesis with pluck-position comb filtering, dispersion allpass, sympathetic bridge coupling, and zero-latency body impulse responses.

## Quick Build (CMake + JUCE 8)
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

## CI/CD Workflows
- `.github/workflows/pages.yml` — Deploys `index.html` to GitHub Pages.
- `.github/workflows/build-plugins.yml` — Builds Windows x64 (`VST3`, `Standalone`) and macOS Universal (`VST3`, `AU`, `Standalone`) and validates with `pluginval --strictness-level 10`.
