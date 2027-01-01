# Jump Node Control – Real-Time 2D 4X Space Strategy Game

An early prototype for a real-time two-dimensional 4X space strategy game with a custom engine written in modern C++ (C++20), designed for large-scale galaxies with high-precision 64-bit coordinates. The game world (galaxy) consists of multiple star systems connected by jump nodes, enabling faster-than-light travel between them. Spacecraft can also jump within a single star system, without the need to use jump nodes. Basic combat is also implemented, featuring projectile, missile and beam weapons.

## Features

- **Large World Simulation:** Double-precision coordinates for seamless navigation across vast, realistic distances.
- **Entity-Component-System (ECS):** Modular, extensible architecture for most game objects and behaviors.
- **Hierarchical Order System:** Move, attack and construction orders can contain suborders. Colonization is unavailable.
- **Pathfinding:** Breadth-first search finds a route with the fewest intersystem jumps.
- **Physics & Collision:** Robust vector/matrix math, polygon and circle collision, projectile/missile/beam logic.
- **DirectX 11 Rendering:** High-performance 2D rendering with lighting, effects, and animation support.
- **ImGui Integration:** In-game GUI for debugging, selection, and information display.
- **Data-Driven Content:** Engine settings and star names are defined in JSON for easy modding and extension.
- **Ships and weapons** use C++ templates for ship layouts and mount positions. Weapon definitions and firing behavior are implemented in C++ too.

## Building on Windows

1. Install Visual Studio 2022 with **Desktop development with C++**, the MSVC v143 x64 tools and a Windows 10 or 11 SDK with the FXC shader compiler.
2. Clone the repository and open `DirectX_Game.sln`. Select **x64** and **Debug**, **Profile** or **Release**.
3. Choose **Build Solution**. The executable is `Bin\<Configuration>\DirectX_Game_<Configuration>.exe`.

The equivalent command in a Visual Studio Developer PowerShell is `msbuild DirectX_Game.sln /p:Platform=x64 /p:Configuration=Release`.

### Dependencies

Git pins the source snapshots in the checkout. The solution builds offline without additional package installs, sibling projects or changes to Visual Studio paths.

| Directory | Source included |
| --- | --- |
| `imgui-master/` | [Dear ImGui](https://github.com/ocornut/imgui) 1.91.6 WIP, including the Win32 and D3D11 backends. Its debugger files are optional. |
| `DirectXTK-main/` | [DirectX Tool Kit](https://github.com/microsoft/DirectXTK) WIC texture loader and the headers it uses. |
| `third_party/rapidjson/` | [RapidJSON](https://github.com/Tencent/rapidjson) 1.1.0 headers. |
| `third_party/plf_colony/` | [PLF Colony](https://github.com/mattreecebentley/plf_colony) 2024 header. |

### Running

Launch `Bin\Release\DirectX_Game_Release.exe` for a Release build. Debug and Profile use their own configuration names. The game opens a console and a Direct3D 11 window. Pass `--no-console` to skip the diagnostics window and preserve redirected output.

The build places `settings.json`, `stars.json`, `Shaders\` and `Textures\` beside the executable. Keep those files and directories together when moving a build. The shader compiler produces the two `.cso` files. The repository includes the JSON files and texture pack. You can start the game from any working directory.

The interface uses Arial from the Windows Fonts directory when available. It falls back to Dear ImGui's embedded ProggyClean font. No separate font file is needed in a build. If you package an older build directory, leave out any leftover `arial.ttf`.

For persistent settings changes, edit the repository's `settings.json` and rebuild. For a standalone copy, edit `settings.json` beside its executable. Startup errors identify the affected file and, for invalid JSON, the byte offset or required field.

### Controls

| Input | Effect |
| --- | --- |
| Move the pointer to an edge | Pan the camera. |
| Scroll the wheel or press numeric keypad `+` / `-` | Zoom. The wheel keeps the point under the cursor in view. |
| Left-click or drag | Select an object or a group. Hold left Shift to toggle a single object or add a group. A fully selected group is removed instead. |
| Right-click | Move selected ships to a point or attack the ship under the cursor. Hold left Shift to append the order to the queue. |
| Middle-click | Open the context menu at the pointer. |
| `B` | Queue construction of a GTSC Faustus at the pointer for each selected operational builder. The site must be inside a system. |
| `S` | Cancel orders and stop engines and weapons on selected ships. |
| `P` / Space | Pause / resume. |
| Escape or Alt+F4 | Exit. |

**Test shortcuts** are available during play. `D` toggles diagnostics and F1 toggles the ImGui demo. `R` creates an explosion at the pointer and `E` creates a looping one. `A` queues an attack for each ship in the first system against the next ship in its list.

### Settings

`settings.json` accepts the following keys. Windowed mode centers the game and reduces the requested client size if necessary to fit the primary desktop work area. Fullscreen uses the configured resolution.

| Key | Units and allowed values |
| --- | --- |
| `screen_resolution.x`, `screen_resolution.y` | Requested client width and height in pixels, integers from 1 to 16,384. The display and GPU must support the requested mode. |
| `windowed` | `true` for a fixed-size window or `false` for fullscreen. |
| `fps_cap` | Zero for uncapped rendering, any negative number for VSync, or a positive frame rate that fits a 1 to 2⁶³−1 nanosecond interval. Simulation runs at 60 ticks per second. |
| `camera_scrolling_speed` | Finite screen pixels per rendered frame of edge scrolling. Zero disables it. Negative values reverse it. |
| `camera_smoothing_factor` | Finite divisor of at least 1. A value of 1 moves immediately. Larger values smooth more. |
| `num_of_systems` | Positive 32-bit integer. Larger galaxies take more time and memory to generate. |

`stars.json` supplies two nonempty arrays of nonempty UTF-8 strings. The historical key `magnitudes` holds Greek letter names. `constellations` holds constellation names such as Boötis.

### Regression tests

From PowerShell in the repository root, run `.\tests\run.ps1` for Release or `.\tests\run.ps1 -Configuration Debug,Profile,Release -Rebuild` for all configurations. The script finds MSBuild, builds the game and shaders, then builds and runs the test program in `Bin\Tests\<Configuration>`.

The script also launches the game with `--smoke-test` from an unrelated directory. This mode requests a hidden 1280 × 720 window and the Direct3D WARP software renderer, skips input capture and exits after one frame. It writes errors to standard error and returns a nonzero exit code. The runner checks missing and malformed files in a temporary copy.

On a Windows machine with a Direct3D 11 GPU, add `-Hardware` to the test command. The additional `--smoke-test-hardware` launch uses the hardware driver and initializes the DirectInput keyboard and mouse. It renders one hidden frame without acquiring either device. Physical input, focus switching and visible fullscreen output still need an interactive check.

For a standalone math and navigation check, run `cl /nologo /std:c++20 /EHsc /utf-8 /Fe:math-tests.exe Navigation.cpp tests\math\*.cpp` from an x64 Developer PowerShell in the repository root, then run `.\math-tests.exe`. These tests use only the standard library.

## Project Structure

| File             | Description                                                      |
|------------------|------------------------------------------------------------------|
| `Main.cpp`       | Entry point, main loop, initialization.                          |
| `Engine.h`, `Engine.cpp` | Engine types, shared state, window, input and frame timing. |
| `Renderer.cpp` | Direct3D resources, texture loading, drawing and presentation. |
| `RuntimeFiles.h` | Executable folder and JSON loading with path diagnostics.        |
| `ECS.h`, `ECS.cpp` | Entity and component storage, lifetime and simulation phases. |
| `Classes.h`, `Classes.cpp` | Orders, templates and shared selection state. |
| `Spacecraft.cpp`, `Weapons.cpp` | Ship construction, movement, order progression and weapon targeting. |
| `Systems.cpp`, `Selection.cpp` | Star systems, jumps, selection and sidebar display. |
| `Functions.h`, `Orders.cpp` | Gameplay entry points and order execution. |
| `World.cpp` | Ship templates, star systems, lanes and world generation. |
| `Game.cpp`, `Input.cpp` | Game initialization, interface and input handling. |
| `Navigation.h`, `Navigation.cpp` | Shortest routes and jump planning without graphics dependencies. |
| `Vector2.h`      | 2D vector math and geometry utilities.                           |
| `Matrix.h`       | 3x3 matrix math for transformations.                             |
| `Rect.h`         | Rectangle and bounding box utilities.                            |
| `Utilities.h`    | Timing, random numbers, math helpers, assertions.                |
| `settings.json`  | Game configuration.                                              |
| `stars.json`     | Star and constellation names.                                    |

## License

The game source is available under the [MIT License](LICENSE). Third-party sources retain their respective licenses and notices in the directories listed above.