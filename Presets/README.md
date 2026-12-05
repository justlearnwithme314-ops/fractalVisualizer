# Fractal Premade Visualizers (`Presets/`)

A starter library of audio-reactive **video backgrounds**, **projector fake-strobe & laser rigs**, **multi-projector stages**, **ultra-stylish multi-layer showpieces**, and **real MilkDrop `.milk` presets** ready for testing.

> **Before running:** Run `.\scripts\build.ps1` inside `D:\Fractal` so the upgraded `MilkWarp` v2 engine (EEL2 `per_frame` scripts, `.milk` drag-and-drop, video echo, chromatic split, symmetry & palettes) is compiled into your executable.

---

## How to Load Presets

- **Quick Hot-Load:** Open **Scenes & Presets** in Fractal and click any entry under **Disk Presets (Hot-Load)** (`StylishShowpieces/...`, `VideoBackgrounds/...`, `ProjectorStrobesAndLasers/...`, `MultiProjectorStages/...`), or click **Refresh** if you add new files.
- **Full Project Open:** Use **File → Open Project** and browse to `Presets\...` (recommended for `MultiProjectorStages\` or multi-projector showpieces, or use **File → Import Scenes** to merge scenes into an existing show).
- **MilkDrop `.milk` Drag & Drop:** Drag **any `.milk` file** straight onto the Fractal window! If a `MilkWarp` node is selected, it hot-swaps into it; otherwise Fractal spawns a new `MilkWarp` node loaded with that `.milk` preset.
- **Download Thousands More MilkDrop Presets:** Run:
  ```powershell
  cd D:\Fractal
  .\scripts\download_milkdrop_presets.ps1
  ```
  (Add `-IncludeOriginal` to also download the classic `presets-milkdrop-original` pack from GitHub!)

---

## 1. `StylishShowpieces/` — Curated Multi-Layer & MilkDrop Profiles

| Preset | Style & Signal Chain | Role |
|---|---|---|
| `01_MilkDrop_AutoDJ_Jukebox.fractal` | `MilkWarp` (auto-cycling `./../MilkDrop` every 18s with live `per_frame` scripts) → `LUT` (Cyberpunk Neon) → `Bloom` | Hands-free MilkDrop VJ deck |
| `02_MilkDrop_Acid_Cathedral.fractal` | 6-fold symmetrical Ultraviolet `MilkWarp` + `LaserScope` Polar Ring → `Blend` (Add) → `Bloom` | Hypnotic cathedral mandala |
| `03_Chrome_Torus_Fluid_Sculpture.fractal` | Live Navier-Stokes `Fluid` wrapped onto a 3D displaced `Primitives3D` Torus Knot + `Starfield` → `LUT` (Teal & Orange) | Luxury 3D metallic sculpture |
| `04_Bioluminescent_Coral_Growth.fractal` | `Cymatics` standing waves seeding `ReactionDiffusion` coral growth → `Feedback` → `Bloom` | Organic cellular reef |
| `05_Cyberpunk_3D_Ribbon_Plexus.fractal` | 3D `AudioRibbon` wave mesh + 3D `ProximityLines` constellation → `Trails` → `LUT` (Cyberpunk) | Futurist EDM/synthwave wall |
| `06_Brutalist_Halftone_Rave.fractal` | Chladni `Cymatics` + `BeamStrobe` cross beams → 8×8 Bayer `Dither` halftone → Magma `ColorRamp` | Techno / underground editorial |
| `07_Velvet_Gold_Sacred_Geometry.fractal` | Superformula `ParametricMath` + `FourierEpicycles` → 6-way `Kaleidoscope` → Fire `ColorRamp` → Warm Film `LUT` | Warm gold/amber concert backdrop |
| `08_Liquid_Laser_Haze_Projector.fractal` | `BeamStrobe` laser fans + `LaserScope` harmonic tunnel → `RadialBlur` → liquid chromatic `MilkWarp` | Stylized volumetric projector laser |
| `09_Prism_Strobe_Matrix_Projector.fractal` | Symmetrical 4-way `Kaleidoscope` beam strobes + `RadialBlur` punch on pure black | Architectural projector strobe rig |
| `10_MilkDrop_Live_Stage_3Projectors.fractal` | **3 simultaneous outputs:** `MilkDrop Video Wall` + `Prism Strobe Projector` + `Neon Laser Projector` | Full 3-projector MilkDrop stage rig |

---

## 2. `MilkDrop/` — Bundled `.milk` Presets (EEL2 `per_frame` Scripts + Scalars)

Fractal's `MilkWarp` engine reads `[preset00]` scalars, `per_frame_init_N` / `per_frame_N` EEL2 math expressions, wave color/position/mystery, video echo orientation/zoom/alpha, borders (`ob_*`/`ib_*`), and `bBrighten`/`bSolarize`/`bInvert` flags cleanly without needing external tools:

- `01_Geiss_Neon_Hyperdrive.milk` · `02_Rovastar_Acid_Lotus.milk` · `03_Flexi_Liquid_Mercury.milk` · `04_Martin_Cyber_Cathedral.milk`
- `05_EoS_Solar_Corona.milk` · `06_Krash_Prism_Tunnel.milk` · `07_Zylot_Biolume_Jellyfish.milk` · `08_Shifter_Fractal_Pulse.milk`
- `09_Fvese_Horizon_Grid.milk` · `10_Aderrasi_Star_Mandala.milk` · `11_Unchained_Void_Vortex.milk` · `12_Phat_Laser_Plasma.milk`

> Want 100% full MilkDrop2 HLSL pixel shaders? You can also run **NestDrop** alongside Fractal and click **`+ Receive`** in **Audio & Video I/O Manager (`Shift+I`) → Spout2 Video Senders**.

---

## 3. `VideoBackgrounds/`, `ProjectorStrobesAndLasers/`, & `MultiProjectorStages/`

- **`VideoBackgrounds/`**: Clean single-scene generators (`01_MilkWarp_Vortex` through `06_Julia_Fractal_Tunnel`) great for LED walls or layering.
- **`ProjectorStrobesAndLasers/`**: Pure-black projector beam strobes, random shutter jumps, fan sweeps, oscilloscopes, Lorenz attractors, and Fourier epicycles (`01` through `06`).
- **`MultiProjectorStages/`**: `01_3Projector_Club_Stage.fractal` (3 outputs on one PC/multi-projector rig) and `02_AutoPilot_Live_Set.fractal` (6 scenes + Cue List + Auto-Pilot).
