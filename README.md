# Resonanz Noise — VST3 Noise Gate (Physical Modeling)

Noise gate em que o "portão" é uma válvula física (massa–mola–amortecedor). O detector empurra a válvula para abrir/fechar; MASS, TENSION e DAMPING mudam a inércia e o "balanço" da abertura, gerando transições naturais sem cliques.

**Controles:** Threshold, Hysteresis, Range, Hold, SC HP (filtro do sidechain), Mass, Tension, Damping, Ceiling (teto do limiter), Output, Soft Clip.

**Segurança na saída do processBlock:** limiter de pico com ataque instantâneo, soft clipper (tanh), hard clip no teto, `ScopedNoDenormals` e saneamento de NaN/Inf/denormals em cada amostra.

## Compilar no GitHub (Windows)
1. Crie um repositório e envie esta pasta (incluindo `.github/`).
2. Abra a aba **Actions** → "Build Windows VST3" roda sozinho (ou clique em *Run workflow*).
3. Baixe o artefato `ResonanzNoise-VST3-Windows-x64` e copie `Resonanz Noise.vst3` para `C:\Program Files\Common Files\VST3`.

## Compilar localmente
```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```
Requer CMake 3.22+ e Ninja (ou Visual Studio 2022, caso escolha outro gerador). O JUCE é baixado automaticamente. Licença JUCE: veja juce.com (AGPLv3 ou comercial).
