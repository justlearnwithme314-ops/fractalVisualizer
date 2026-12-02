# Fractal

Node-based, audio-reactive **OpenGL 3.3 / ISF** live visual synthesizer, shader modular workstation, and multi-projector VJ engine (C++17, GLFW, GLEW, Dear ImGui, PortAudio, optional FFmpeg & Spout2).

> See [docs/FEATURE_STATUS.md](docs/FEATURE_STATUS.md) for the detailed module inventory and engineering notes.

## Features

- **425 Module Entries (83 Built-in + ISF Shader Library)**:
  - **Generators & Audio Visualizers**: `Waveform`, `Spectrum`, `SineWave`, `Lissajous`, `Polygon`, `Starfield`, `Ocean`, `AudioTexture`, `AudioMeter`, `AudioRibbon`, `ParticleSystem`, `ProximityLines`, `Primitives3D`, OBJ `Model`, `Fractal`, `Shape`, `Metaballs`, `Noise`, `Ramp`, `ColorRamp`.
  - **Effects, Compositing & GPU Simulations**: `Blend` (32 modes), `Mix`, `MultiMix`, `Mask`, `Bloom`, `Dither`, `Fit`, `Projection`, `Feedback`, `Fluid`, `ReactionDiffusion`, `OpticalFlow`, `Curves`, `LUT` (`.cube` + built-in looks), `ImageAnalyze`, `Palette`, `Formula` (live GLSL editor), `PaintCanvas`, `Comment`.
  - **Media & Streams**: `ImageFile`, `ImageFolder`, `JpegFolder`, `VideoFile`, `VideoStream` (incl. YouTube via `yt-dlp`), `VideoCapture` / `VideoCaptureDS`, `SpoutReceiver` / `SpoutSender`.
- **Audio Capture (Mic, Line-In & Windows System Sound Loopback)**:
  - PortAudio mic/line-in devices **plus** zero-driver **Windows WASAPI System Audio Loopback** (`System Audio (Default Output)` and per-endpoint playback capture — reacts directly to Spotify, browsers, DAWs, or system audio without Stereo Mix or virtual cables).
- **Unified Audio & Video I/O Manager (`Shift+I` / top-bar `I/O`)**:
  - 3-tab control hub for **Audio Input** (8-band live spectrum, Peak/Vol/Beat meters, WASAPI loopback + PortAudio devices, Gain/Smoothing/Range), **Video Inputs** (+Video File, +Image File, URL/YouTube Stream, Webcams/Capture cards, Spout2 Senders, active scene media toggle table), and **Video Outputs & Projectors** (live projector matrix, Mute, Follow Master, SpoutSender, PNG/MP4 export).
- **Global BPM Transport & Modulation Bus**:
  - Play/Pause, Rewind, BPM (20–300), Tap Tempo, beat/bar sync, 8-band FFT (`SubBass`..`Air`), spectral `Onset`, `Centroid`, BPM-synced LFOs, inline algebraic `Expression` evaluator, `ModMatrixPanel` (`Shift+M`), `Macro1..8`, `XY1..2`, `MouseX/Y`, `Gamepad`.
- **Bidirectional MIDI & OSC**:
  - Live MIDI input with channel filter, CC/Note/PitchBend/Aftertouch/NoteGate, **24-PPQN MIDI Clock sync**, MIDI Learn, live MIDI Monitor, `MidiOutput`, `Special/MidiSender`, and UDP OSC receiver (`OSCSender` + receiver on port `9000`).
- **Serial Port Light Forwarder & DMX (Arduino / Microcontrollers)**:
  - Native Win32/POSIX serial (`SerialPort` / `SerialManager`) supporting `CSV`, `Key:Val`, `BinaryFrame`, and **Adalight** protocols, `Special/SerialSender` with input RGB sampling, inbound Arduino ADC/sensor parsing (`Serial1..4`), built-in copyable Arduino sketches, and `Special/ArtNetSender` (UDP DMX512 port `6454`).
- **Live VJ Show Control, Presets & Transitions**:
  - Master `Dimmer`, `Speed`, `Blackout`, `Strobe`, `Freeze`, custom Key/MIDI effect Power/Bypass/Hold bindings (`Shift+K`).
  - **10 Quick Preset Slots** (`F1..F10` / `Shift+F1..F10`), `Presets/` folder disk hot-loading + file auto-reload (`Shift+B`), and `1..9` / `[`/`]` scene switching with GPU transitions (`Cut`, `Crossfade`, `Additive`, `Wipe Left`, `Zoom Dissolve`).
- **Multi-Screen & Multi-Projector Outputs**:
  - `OutputWindowManager` + `OutputManagerPanel` (`Shift+O`): shared-context GLFW windows per display/projector with independent Scene/Master routing, **Mute**, **Follow Master (BLK/Dim/Strobe)**, spanning UV crop, 4-corner keystone warp, 4-edge soft blending, brightness/flip, calibration grid, and Identify Outputs.
- **Export, Undo & Headless CLI**:
  - PNG snapshots (`Ctrl+Shift+E`), FFmpeg MP4 video recording (`REC`), 7 starter templates, node-graph Minimap & Grid Snap, full `UndoHistory` (`Ctrl+Z` / `Ctrl+Y`), and headless CLI (`--validate`, `--render`, `--frame`, `--screenshot`, `--test-modules`, `--no-audio`).

## Repository Layout

```text
Fractal/
├── CMakeLists.txt            # CMake build configuration (FetchContent + optional FFmpeg/Spout2)
├── EULA.txt
├── README.md
├── setup.bat                 # Windows one-click dependency install + Release build
├── Builtin/                  # Built-in ISF shaders (Color, Effects2D, Geometry, Layers, Special)
├── Modules/                  # 14 categorized ISF shader folders (171 shaders)
├── Presets/                  # Drop .fractal / preset files here for hot-loading
├── docs/
│   └── FEATURE_STATUS.md     # Module catalog & implementation status
├── examples/
│   └── Example.fractal       # Sample multi-scene project
├── include/                  # C++ headers (audio/, core/, modules/, ui/, video/)
├── scripts/
│   ├── install_dependencies.ps1
│   └── build.ps1
├── shaders/                  # ISF GLSL preamble vertex/fragment shaders
└── src/                      # C++17 source files (audio/, core/, modules/, ui/, video/)
```

## Build Instructions (Windows)

### Option A — One-click setup
Run `setup.bat` from the repository root. It checks/installs Git, CMake, MSVC Build Tools, optional FFmpeg (`third_party/ffmpeg`), and `yt-dlp`, then configures and builds `build\Release\Fractal.exe`.

### Option B — PowerShell scripts
```powershell
powershell -ExecutionPolicy Bypass -File scripts\install_dependencies.ps1
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Config Release -Run
```
*(Pass `-NoFFmpeg` or `-NoYtDlp` to `install_dependencies.ps1` if you want a minimal build without video streaming/recording.)*

### Option C — Manual CMake
```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
```
CMake automatically downloads GLFW 3.4, GLEW 2.2.0, Dear ImGui (docking), nlohmann/json, stb, PortAudio, and Spout2 via `FetchContent` into `build/`, and copies `shaders/`, `Modules/`, `Builtin/`, `examples/`, and `EULA.txt` next to `Fractal.exe`.

## Keyboard Shortcuts & CLI

| Shortcut | Action |
|---|---|
| `Space` | Transport Play / Pause |
| `1..9`, `[` / `]` | Switch active scene (with configured GPU transition) |
| `F1..F10` / `Shift+F1..F10` | Load / Save Quick Preset Slot |
| `Shift+M` | Toggle Mod Matrix Panel |
| `Shift+P` | Toggle Performance Panel |
| `Shift+U` | Toggle Undo History Panel (`Ctrl+Z` / `Ctrl+Y`) |
| `Shift+K` | Toggle Show Control & Effect Keybinds Panel |
| `Shift+B` | Toggle Hot-Load Presets Browser |
| `Shift+O` | Toggle Multi-Screen / Projector Output Manager |
| `Shift+I` | Toggle Audio & Video I/O Manager (incl. System Sound Loopback) |
| `Ctrl+Shift+E` | Export PNG Snapshot |

### CLI Examples
```powershell
build\Release\Fractal.exe --no-audio --test-modules
build\Release\Fractal.exe --validate examples\Example.fractal
build\Release\Fractal.exe --no-audio --frames 3 --screenshot preview.png
build\Release\Fractal.exe --no-audio --render out.mp4 --duration 2 --fps 30
build\Release\Fractal.exe --no-audio --frame 0.0,0.5,1.0 --out-dir frames
```
# fractalVisualizer
