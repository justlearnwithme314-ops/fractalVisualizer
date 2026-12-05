# Feature status

Snapshot taken **before** the module-catalog work, covering every entry of the planned
"Add Module" menu. 230 menu entries in total.

Legend: ✅ implemented · 🟡 half-implemented / needs rework · ❌ missing

## Built-in modules (top half of the menu) — 54

| Menu | Module | Before | Notes |
|---|---|---|---|
| Color | ColorHSB, ColorRGB | ❌ ❌ | |
| Effects2D | Array, ChromaKeyFast, Contrast, HueSaturation, LumaKey, NoiseBlur, Pixelate, Posterize, RadialBlur, Resolution, Trails, Transparency | ❌ ×12 | |
| Effects2D | Invert, Kaleidoscope | 🟡 🟡 | only as sample ISF files, not built-ins |
| Geometry | Lissajous, Polygon, SineWave, Spectrum, Waveform | 🟡 ×5 | flat 2D only, no Transform chain, no audio links |
| Geometry | DepthTest, Model, Starfield | ❌ ×3 | Model needs OBJ loader + depth buffer |
| Layers | Blend | 🟡 | sample ISF, 6 blend modes only |
| Layers | InputSelector, Mask, Mix, MultiMix, Null | ❌ ×5 | |
| Media | VideoFile, VideoStream | 🟡 🟡 | one combined "Video Stream" module, no file picker / loop / speed |
| Media | ImageFile, ImageFolder, JpegFolder, VideoCapture, VideoCaptureDS, VideoFolder | ❌ ×6 | image loading was a stub |
| Special | Fractal | ✅ | |
| Special | ISFShader | 🟡 | only via drag & drop, no file parameter / reload |
| Special | Antialias, GLSLShader, Iterator, OSCSender, Restart, SpoutReceiver, Text, TextFile | ❌ ×8 | |
| Transforms | RotateAxis, RotateVector, Scale, Translate | ❌ ×4 | |

## Menu commands — 4
| Scenes ▸ (insert scene), SceneInput, Search..., Paste | ❌ ×4 | (scenes existed only in the top menu bar) |

## ISF library (bottom half of the menu) — 172 shaders, all ❌

| Folder | Count |
|---|---|
| Blur | 8 |
| Color Adjustment | 11 |
| Color Effect | 21 |
| Distortion Effect | 15 |
| Film | 3 |
| Generator | 21 |
| Geometry Adjustment | 15 |
| Glitch | 17 |
| Halftone Effect | 8 |
| Masking | 6 |
| Sharpen | 3 |
| Stylize | 29 |
| Tile Effect | 5 |
| v002 | 10 |

## Half-implemented systems that had to be reworked
1. **Parameters** – no text/file parameters (needed by ImageFile, Text, ISFShader, VideoFile…),
   no audio *link* (the chain icon on every parameter), no inline editing inside the node.
2. **Node UI** – parameters only in a side panel; the target design shows them inside each node with
   power / bypass toggles and a link button per parameter.
3. **Add-module menu** – flat searchable list instead of a categorised context menu.
4. **Image loading** – `TextureManager::loadTexture` was a stub.
5. **ISF host** – no `IMPORTED` images, no pass `WIDTH/HEIGHT` expressions (many library
   shaders such as multi-pass blurs and glows depend on these), no `inputImage` size uniforms.
6. **Video** – file / URL / YouTube were one module without transport controls.
7. **Geometry** – drawn flat in 2D; no 3D transform/depth support.
8. **Scenes** – no SceneInput (using another scene as a source), no copy/paste.
9. **File dialogs** – paths had to be typed by hand.



---

# Status after the rework

All 223 modules in the menu exist and pass `--test-modules` (build, render, no GL
errors, non-empty output): 52 built-ins + 171 ISF library shaders, plus Scenes ▸,
SceneInput, Search... and Paste. Every module has its settings names, order and
defaults defined.

| Area | Status |
|---|---|
| Color, Effects2D, Geometry, Layers, Media, Special, Transforms | ✅ all 52 |
| ISF library (14 folders) | ✅ all 171 |
| Output node (layered pins), MultiMix with growing pins | ✅ |
| Geometry chains in 3D (Transforms / Color / DepthTest / Array / Iterator / Antialias) | ✅ |
| Parameter links incl. Iterator index | ✅ |
| Project New / Open / Recent / Import / Save / Save As, unsaved-changes prompt | ✅ round-trip verified |

## Design decisions worth reviewing
These behave sensibly but are open to change:

- **ColorHSB / ColorRGB**: set an absolute color (HSB 1/1/1 = red); Override replaces upstream colors, Additive draws with additive blending.
- **Array**: copies = 1 + Amount × 10 per axis, Distance = spacing in frame units (frame height = 2).
- **Starfield** Stars/sec × 20 stars spawned per second; **Spectrum** Threshold is in dB.
- **RotateAxis / RotateVector** angles are in degrees; **Rotate** (library) and Effects2D angles are 0..1 turns.
- **Text** Size: 10 ≈ 20 % of the frame height; Line # -1 = all lines.
- **VideoCaptureDS** Size list is a fixed set of common modes; **Opts** opens the driver's property dialog.

## Known gaps
- **VideoFile → Audio / Audio Gain**: present but disabled — playing the video's sound track is not implemented yet.
- **IMPORTED images, pass sizes** in third-party ISF files are supported; ISF 'audio' inputs with a MAX sample count use the full buffer.
- UI interactions (dragging, menus, file dialogs) were exercised through rendering and saving, not by clicking through every module by hand.

---

# Infinite Visualizer Feature Port (2026-12)

Visualizer capabilities ported from `n1m21n/Infinite` into Fractal (`422` total registry entries: `80` built-ins + `342` ISF scans, all passing `--test-modules` with `0 failed, 0 GL errors, 0 blank` and `0` core unit check failures):

- **Global BPM Transport (`Transport.h/.cpp`)**: Play/Pause, Rewind, BPM (20–300), Tap Tempo, beat/bar phase, project persistence, and scene-time sync.
- **Modulation & Control Bus (`Module.h/.cpp`, `AudioAnalyzer.h/.cpp`, `Expression.h/.cpp`, `MidiInput.h/.cpp`, `OscReceiver.h/.cpp`)**:
  - 8-band spectrum (`SubBass`..`Air`), spectral flux `Onset`, `Centroid`, `BeatPhase`, `BarPhase`, `TriangleLFO`, `SquareLFO`, `NoiseLFO`, BPM-synced LFOs, power `curve`, and `invert`.
  - Inline algebraic `Expression` evaluator (`sin`, `cos`, `lerp`, `if`, `noise`, `rand`, `t`, `bpm`, `beats`, `vol`, `bass`, `b0..b7`, `m1..m8`, `lo`, `hi`).
  - Live WinMM `MidiInput` + MIDI Learn, UDP `OscReceiver` (port 9000), `Macro1..8`, `XY1X..XY2Y`, `ImageLuma`, `ImageMotion`.
- **Output & Batch CLI (`Renderer.cpp`, `VideoRecorder.h/.cpp`, `SpoutBridge.h/.cpp`, `NetworkModules.h/.cpp`)**:
  - PNG snapshots (`File → Export PNG Snapshot...` / `Ctrl+Shift+E`), FFmpeg MP4 video recording (`File → Record Video (MP4)...` / `REC`), `Special/SpoutSender`.
  - CLI `--validate`, `--render --duration --fps`, `--frame --out-dir`, and `.png` support for `--screenshot`.
- **New Built-in Visual, Simulation & 3D Modules**:
  - Shaders: `Blend` (32 modes), `Bloom`, `Dither`, `Fit`, `ColorRamp`, `Ramp`, `Noise`, `Shape`, `Projection`, `Metaballs`.
  - GPU Simulations & Grading (`SimulationModules.h/.cpp`): `Feedback`, `Fluid`, `ReactionDiffusion`, `OpticalFlow`, `Curves`, `LUT` (`.cube` + built-in looks), `ImageAnalyze`, `Palette`.
  - Audio & 3D (`Visual3DModules.h/.cpp`): `AudioTexture`, `AudioMeter`, `AudioRibbon`, `ParticleSystem`, `ProximityLines`, `Primitives3D`, `Ocean`.
  - Interactive (`InteractiveModules.h/.cpp`): `Formula` (live GLSL editor), `PaintCanvas`, `Comment`.
- **UI Panels & Editor UX**:
  - `ModMatrixPanel` (`Shift+M`), `PerformancePanel` (`Shift+P`), `HistoryPanel` (`Shift+U`) backed by `UndoHistory` (`Ctrl+Z` / `Ctrl+Y`), `TemplatesWindow` (7 starter patches + Keyboard Shortcuts), node-graph Minimap, Grid Snap, and top-bar Transport/REC strip.

---

# Live Show Control, Hardware I/O & Multi-Projector Outputs (2026-12)

`425` total registry entries (`83` built-ins + `342` ISF scans), passing `--test-modules` with `0 failed, 0 GL errors, 0 blank` and `0` core unit check failures:

- **Bidirectional MIDI (`MidiInput.h/.cpp`, `MidiOutput.h/.cpp`, `NetworkModules.h/.cpp`)**: Channel filter (`All` or `1..16`), CC/Note/PitchBend/Aftertouch/NoteGate, MIDI Clock sync (`0xF8`/`0xFA`/`0xFC`), MIDI Learn for both CC & Notes, live MIDI Monitor, `MidiOutput`, and `Special/MidiSender`.
- **Serial Port Light Forwarder (`SerialPort.h/.cpp`, `SerialManager.h/.cpp`, `NetworkModules.h/.cpp`)**: COM/tty enumeration, `CSV` / `Key:Val` / `Binary Frame` / `Adalight` protocols, `Special/SerialSender` with input RGB sampling, inbound Arduino ADC/sensor parsing (`LinkSource::Serial1..4`), and copyable Arduino sketches.
- **Extended Show & Effect Control (`ShowControl.h/.cpp`, `NetworkModules.h/.cpp`, `Module.h/.cpp`)**: `Special/ArtNetSender` (UDP DMX512 port `6454`), `MouseX/Y` & `Gamepad` axis `LinkSource`s, master `Dimmer`, `Speed`, `Blackout` (`BLK`), `Strobe`, `Freeze` (`FRZ`), and customizable Key/MIDI effect Power/Bypass/Hold bindings (`ShowControlPanel`, `Shift+K`).
- **Hot-Loadable Presets & Scene Switching (`PresetManager.h/.cpp`, `PresetsPanel.h/.cpp`, `Renderer.cpp`)**: `1..9` / `[`/`]` scene switching with GPU transitions (`Cut`, `Crossfade`, `Additive`, `Wipe Left`, `Zoom Dissolve`), `F1..F10` / `Shift+F1..F10` Quick Preset Slots, and `Presets/` folder disk hot-loading + file-change auto-reload (`Shift+B`).
- **Multi-Screen & Multi-Projector Outputs (`OutputWindowManager.h/.cpp`, `OutputManagerPanel.h/.cpp`)**: Shared-context GLFW output windows per display/projector, independent Scene or Main Master routing, per-output **Mute** & **Follow Master (Blackout/Dimmer/Strobe)**, spanning UV crop, 4-corner keystone warp, 4-edge soft blending + gamma, flip/brightness, calibration grid, and Identify Outputs (`Shift+O`).
- **Windows WASAPI System Audio Loopback & Audio/Video I/O Manager (`AudioCapture.h/.cpp`, `AudioVideoIOPanel.h/.cpp`)**: Direct capture of default or per-device Windows playback audio (`AUDCLNT_STREAMFLAGS_LOOPBACK`) without virtual cables, plus unified 3-tab `Audio & Video I/O Manager` (`Shift+I` / top-bar `I/O`) for fast audio routing, live video/camera/Spout input management, and projector output matrix control.
- **Live Amateur Stage Readiness Suite (`432` total registry entries: `90` built-ins + `342` ISF scans)**:
  - **Tier 1 Stage Core**: `AutoPilot` (Sequential/Shuffle/PingPong by Seconds/Bars/Drops), Song Cue List (`fireCue` / `fireNextCue`), Audio **Auto-Gain Control (AGC)** & **Auto-BPM** detection (`AudioAnalyzer.h/.cpp`), A/B Deck Dual-Scene Crossfader + Deck B/Next Cue Blind Preview (`PreviewWindow.cpp`), `Stage Lock`, Periodic Crash-Recovery Autosave, Global Panic (`Shift+Backspace`), and `ShowControlPanel` Hold Strobe edge fix.
  - **Tier 2 Projection, Overlay & Sync**: Persistent PNG Logo + Banner `StageOverlay` (`StageOverlay.h/.cpp`), Multi-Slice Projection Mapping & Polygon Blackout Masks (`OutputWindowManager.h/.cpp`, `OutputManagerPanel.cpp`), MIDI Controller LED Feedback (`Generic / Launchpad / Akai APC`, `MidiFeedback.h/.cpp`), and Beat/Bar Quantized Triggers (`StageEngine.h/.cpp`).
  - **Tier 3 Stage Ecosystem**: UDP LAN Beat-Link clock sync (`LanBeatSync.h/.cpp`, port `20808`), Art-Net DMX512 Stage Fixture Patcher (`DmxPatcher.h/.cpp`, `LightingDmxPanel.h/.cpp`), Per-Module Frame Profiler (`Module.h`, `Scene.cpp`) + Per-Output Render Scale, Built-in WAV Track Player (`AudioTrackPlayer.h/.cpp`), and `MilkWarp` feedback engine + `.milk` preset import (`StageVisualModules.h/.cpp`), all surfaced in `Stage Control Deck` (`Shift+G` / `STAGE`).
