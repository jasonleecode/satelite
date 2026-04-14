# Earth Satellite Constellation Visualization

A real-time 3D visualization of Earth's satellite constellations built with **Qt6** and **OpenGL 3.3 Core Profile**.

![Satellite Visualization](./preview.png)

## Features

- **Procedural Earth surface** — oceans, forests, deserts, mountain peaks, polar ice caps, and night-side city lights, all generated in GLSL without any texture files
- **Atmospheric rim glow** — Fresnel-based scattering on the limb with day/night color variation
- **~2 500 satellites** across four orbital shells modeled after real-world constellations
- **Starfield background** — 8 000 stars distributed uniformly on the celestial sphere
- **Real-time animation** — satellite positions integrated from Keplerian orbital mechanics every frame
- **Interactive camera** — drag to orbit, scroll to zoom, keyboard speed control

## Orbital Shells

| Shell | Planes | Sats / Plane | Total | Inclination | Altitude | Color |
|-------|-------:|-------------:|------:|------------:|----------:|-------|
| Main LEO belt  | 72 | 22 | 1 584 | 53.0° | 550 km | Warm white |
| Mid-inclination | 36 | 20 |   720 | 70.0° | 570 km | Sky blue   |
| Sun-synchronous | 24 | 16 |   384 | 97.6° | 560 km | Mint green |
| MEO ring        | 18 | 12 |   216 | 45.0° | 1 200 km | Coral    |

## Requirements

| Dependency | Version |
|---|---|
| Qt | 6.x (Core, Gui, Widgets, OpenGL, OpenGLWidgets) |
| CMake | ≥ 3.16 |
| C++ | 17 |
| OpenGL | 3.3 Core Profile |

On Ubuntu / Debian:
```bash
sudo apt install qt6-base-dev qt6-base-dev-tools libqt6opengl6-dev cmake g++
```

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

## Run

```bash
./build/SatelliteViz
```

## Controls

| Input | Action |
|---|---|
| Left-drag | Orbit camera |
| Scroll wheel | Zoom in / out |
| `+` / `=` | Speed up simulation (×1.5) |
| `-` | Slow down simulation (÷1.5) |
| `Space` | Pause / resume |

## Project Structure

```
.
├── CMakeLists.txt      # Build configuration
├── main.cpp            # Application entry point, OpenGL format setup
├── earthwidget.h       # QOpenGLWidget subclass declaration
└── earthwidget.cpp     # All rendering logic, shaders, and orbital mechanics
```

## Implementation Notes

**Shaders** — all shaders are embedded as raw string literals in `earthwidget.cpp`. No external shader files are needed.

**Procedural terrain** — 6-octave FBM value noise drives the land/ocean threshold. Biome color (forest, desert, mountain, ice) is chosen from secondary noise and latitude.

**Orbital mechanics** — each satellite is defined by `(radius, inclination, RAAN, initial phase, angular velocity)`. The ECI position at time *t* is:

```
x = r (cos Ω cos u − sin Ω cos i sin u)
y = r  sin i sin u
z = r (sin Ω cos u + cos Ω cos i sin u)
```

where `u = phase₀ + ω · t · timeScale`.

**Performance** — all ~2 500 satellite positions are updated on the CPU and uploaded to a `GL_DYNAMIC_DRAW` VBO (~60 KB/frame). Satellites are rendered as `GL_POINTS` with point-sprite glow in the fragment shader.

## License

MIT
