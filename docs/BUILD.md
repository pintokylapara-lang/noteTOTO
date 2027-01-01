# Build noteT0T0

## Prerequisites

- CMake 3.22+
- A C++20 compiler
- Internet access for the CMake JUCE FetchContent checkout
- Windows: Visual Studio 2022 with Desktop C++
- macOS: Xcode command-line tools
- Linux: ALSA, JACK, X11 or Wayland development packages

### Windows

```powers
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

### macOS

```bash
cmake -S . -B build -G Xcode
cmake --build build --config Release
```

### Linux

```bash
sudo apt-get update
sudo apt-get install build-essential cmake pkg-config libasound2-dev \
  libjack-jackd2-dev libx11-dev libxext-dev libfreetype-dev libgl1-mesa-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

JUCE fetches automatically through CMake. ONNX Runtime is deliberately optional:
the C++ fallback and Python fallback work without an ONNX model.

## Python analyzer

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install numpy scipy onnxruntime
python3 Python/notet0t0_analyzer.py input.wav analysis.json
python3 Python/notet0t0_analyzer.py input.wav analysis.json model.onnx
```
