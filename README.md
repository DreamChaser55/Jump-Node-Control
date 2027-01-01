# Jump Node Control – Real-Time 2D 4X Space Strategy Game

An early prototype for a real-time two-dimensional 4X space strategy game with a custom engine written in modern C++ (C++20), designed for large-scale galaxies with high-precision 64-bit coordinates. The game world (galaxy) consists of multiple star systems connected by jump nodes, enabling faster-than-light travel between them. Spacecraft can also jump within a single star system, without the need to use jump nodes. Basic combat is also implemented, featuring projectile, missile and beam weapons.

## Features

- **Large World Simulation:** Double-precision coordinates for seamless navigation across vast, realistic distances.
- **Entity-Component-System (ECS):** Modular, extensible architecture for most game objects and behaviors.
- **Hierarchical Order System:** Entities execute complex, nested orders (move, attack, construct, colonize, etc.) with suborders and state tracking.
- **Pathfinding:** Breadth-first search finds a route with the fewest intersystem jumps.
- **Physics & Collision:** Robust vector/matrix math, polygon and circle collision, projectile/missile/beam logic.
- **DirectX 11 Rendering:** High-performance 2D rendering with lighting, effects, and animation support.
- **ImGui Integration:** In-game GUI for debugging, selection, and information display.
- **Data-Driven Content:** Engine settings and star names are defined in JSON for easy modding and extension.
- **Entity Templates:** Add new ship types or weapons via entity templates.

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

### Regression tests

From PowerShell in the repository root, run `.\tests\run.ps1` for Release or `.\tests\run.ps1 -Configuration Debug,Profile,Release -Rebuild` for all configurations. The script finds MSBuild, builds the game and shaders, then builds and runs the test program in `Bin\Tests\<Configuration>`. The graphics tests use the Direct3D WARP software renderer.

### Running

- Run the built executable. The game will initialize a console window for debug output and the main game window.
- Use mouse and keyboard to interact with the game world.

## Project Structure

| File             | Description                                                      |
|------------------|------------------------------------------------------------------|
| `Main.cpp`       | Entry point, main loop, initialization.                          |
| `Engine.h`       | Rendering, DirectX objects, global engine settings.              |
| `ECS.h`          | Entity-Component-System core and component definitions.          |
| `Classes.h`      | Orders, templates, and supporting gameplay classes.              |
| `Functions.h`    | Order execution, pathfinding, and entity logic.                  |
| `Vector2.h`      | 2D vector math and geometry utilities.                           |
| `Matrix.h`       | 3x3 matrix math for transformations.                             |
| `Rect.h`         | Rectangle and bounding box utilities.                            |
| `Utilities.h`    | Timing, random numbers, math helpers, assertions.                |
| `settings.json`  | Game configuration.                                              |
| `stars.json`     | Star and constellation names.                                    |

## License

The game source is available under the [MIT License](LICENSE). Third-party sources retain their respective licenses and notices in the directories listed above.