# Resonanz Noise — Windows VST3

JUCE 8.0.6 / C++17. Build on GitHub Actions with Windows Server 2022, MSVC x64 and Ninja.

## Build
1. Upload the complete folder contents to a GitHub repository.
2. Open **Actions** and run **Build Resonanz Noise (Windows)**.
3. Download the `ResonanzNoise-VST3-Windows` artifact.
4. Install the complete `Resonanz Noise.vst3` bundle in Reaper's VST3 folder, then run **Clear cache / Re-scan** in Reaper.

## Crash troubleshooting
- Remove older copies of `Resonanz Noise.vst3` before installing the new build; duplicate versions can cause Reaper to load an old binary.
- Test in Reaper's Plug-in Manager with a rescan.
- If it still crashes, capture the Reaper crash report and send the faulting module / exception code.

This package contains defensive guards for host buffer channel negotiation and invalid state data. It has not been runtime-tested inside Reaper in this environment.
