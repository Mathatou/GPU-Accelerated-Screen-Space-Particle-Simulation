# GPU-Accelerated Screen-Space Particle Simulation

A real-time rain simulation in C++ and OpenGL 4.5. Up to one million drops are simulated on the GPU and bounce off the scene using only what the camera sees: the depth and normal images.

![Rain falling on a tree, a rotating cube, a river and its banks](docs/scene.jpg)

## Features

- **Particle simulation** in a compute shader: movement, lifetime, respawn and collisions
- **Screen-space collisions** with the depth and normal buffers, with no collision geometry
- **GPU culling**: only the drops on the screen are drawn, with an indirect draw call
- **Deferred shading** with a sun and a point lamp
- **Soft shadows** from a shadow map filtered with 16 samples
- **Screen-space reflections** on the river

## Build

You need CMake 3.16 or later, a C++17 compiler, a GPU with OpenGL 4.5, and [GLM](https://github.com/g-truc/glm) installed where CMake can find it. SDL3, geGL and Dear ImGui are Git submodules, so clone with `--recursive`:

```bash
git clone --recursive --shallow-submodules https://github.com/Mathatou/GPU-Accelerated-Screen-Space-Particle-Simulation.git particles
cd particles
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=17
cmake --build build
cd build && ./Particle
```

Start the program from the `build` folder, because the shaders are loaded by relative path.

The submitted ZIP does not contain the libraries. To build, clone the repository as shown above.

## Controls

The program starts with **one drop**. Press F1 to free the mouse, then raise the number of drops with the slider.

| Input | Action |
|---|---|
| Z / Q / S / D | Move |
| Mouse | Look around |
| Space / left Ctrl | Up / down |
| Mouse wheel | Camera speed |
| F1 | Free the mouse to use the menu |
| F10 | Manual drop colour |
| F11 | Full screen |
| H | Help |
| R | Reset the camera |
| Esc | Quit |

A checkbox in the menu turns the drops that bounce off the rotating cube yellow.

## How a frame is drawn

| Pass | Shaders in `src/shaders` | Result |
|---|---|---|
| 1. Shadow map | `shadow.vert`, `shadow.frag` | Depth seen from the sun |
| 2. Particles | `0_particle.comp` | Moved drops and the list of visible ones |
| 3. Geometry | `0_geometry.vert`, `0_geometry.frag` | Colour, normal, roughness and depth |
| 4. Lighting | `0_display.vert`, `0_light.frag` | Lit image |
| 5. Display | `0_display.vert`, `0_display.frag` | Image with reflections |
| 6. Drops | `0_particle.vert`, `0_particle.frag` | Drops drawn as short lines |

The passes are issued from `Scene::DrawScene` in `src/scene.cpp`.

## Performance

GPU time per frame at 2048 x 1536 on an NVIDIA RTX 3050 Laptop GPU, plugged in:

| Drops | Time |
|---|---|
| 100,000 | 1.7 ms |
| 500,000 | 3.6 ms |
| 1,000,000 | 5.8 ms |

To repeat the measurements, from the root of the project:

```bash
pip install glfw PyOpenGL numpy pillow
python docs/benchmark.py src
```

## Documentation

The [project report](docs/ACG_report.pdf) explains the techniques, the measurements and the known limitations.

## References

- C. Schlick, *An Inexpensive BRDF Model for Physically-based Rendering*, 1994 (Fresnel approximation)
- [opengl-tutorial.org, Tutorial 16](https://www.opengl-tutorial.org/intermediate-tutorials/tutorial-16-shadow-mapping/) (shadow sampling)
- H. Schechter, R. Bridson, *Evolving Sub-Grid Turbulence for Smoke Animation*, 2008 (integer hash)

Libraries: [SDL3](https://www.libsdl.org/), [geGL](https://github.com/dormon/geGL), [GLM](https://github.com/g-truc/glm), [Dear ImGui](https://github.com/ocornut/imgui)
