# Resonanz Noise

Adaptive noise gate / expander VST3 built with JUCE 8 and C++17.

## Build (Windows 64-bit)

The GitHub Actions workflow in `.github/workflows/build-windows.yml` configures the Visual Studio 2022 x64 generator, builds the VST3 target, and publishes the plugin as an artifact.

For a local build, install Visual Studio 2022 with the Desktop development with C++ workload and CMake, then run:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target ResonanzNoise_VST3 --parallel
```

JUCE 8.0.6 is fetched by CMake at configure time, so the first build requires internet access. The plugin is VST3-only and supports mono/stereo buses.

## DSP safety

`processBlock` uses `juce::ScopedNoDenormals`, sanitizes non-finite/subnormal samples, uses an adaptive envelope/noise-floor gate with hold and soft-knee behavior, and applies a linked output limiter plus a final soft-clip safety stage.

## Parameters

Threshold, Attack, Release, Hold, Range, Soft Knee, Noise Adapt, Safety Ceiling.
