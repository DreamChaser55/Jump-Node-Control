# Jump Node Control code review

The original review covered all 22 tracked files at `34343f4` on `main`, including 8,981 lines of C++ and HLSL. Source locations, reproduction results and original recommendations refer to that snapshot. Each completed section starts with the implemented fix and its regression test.

**Progress** — All 12 high-priority defects, 7 gameplay and rendering issues and 2 build and launch issues have been fixed in separate commits on `fix/high-priority-defects`.

## Verification after the fixes

- All 20 regression groups in `tests/regression.cpp` passed in x64 Debug, Profile and Release builds. Each H and G entry below names its matching test. The tests use small controlled systems, seeded grid ships, generated textures and Windows message injection.
- At 30, 60 and 144 rendered frames per second, the same one-second scenario advanced 120 m, gained 60 drive charge points and dealt 60 beam damage. The seeded zoom comparison dealt 162 damage in both views. The scene test checked queued vertex positions and lights before GPU submission.
- The window test uses a message-only Win32 window. The pointer test feeds raw pixels through the camera and selection handlers. Interactive input, physical focus switching and hardware presentation still need a graphical playthrough with the actual game assets.
- The earlier H and G Release suite also passed under MSVC AddressSanitizer with the prebuilt dependencies. The B1 build was verified separately using MSBuild with the checked-in sources.
- A clean copy of the B1 Git index in a path containing spaces built both shaders, the game and the regression executable with Visual Studio 2022 and the Windows 10.0.26100 SDK. All 19 groups passed in x64 Debug, Profile and Release without external project paths, extra include settings, debugger visualizers or the texture pack.
- The clean B2 build includes the texture pack. Each x64 configuration passed the 20 C++ groups and three launches from outside its output folder. The game rendered a hidden frame with WARP, exited with code 1 and the exact missing texture path in a second run, and reported the byte offset of malformed settings in a third. The launcher skips DirectInput in this test mode.

To repeat the build and tests from PowerShell in the repository root, run `.\tests\run.ps1 -Configuration Debug,Profile,Release -Rebuild`. Omitting `-Configuration` runs Release only. The runner finds MSBuild and keeps the generated fixtures in a temporary directory.

## Original priorities

Two failures stand out in the simulation. A destroyed ship can leave a live beam pointing into freed storage. A constructed ship can allocate millions of orders for an ordinary trip. Both deserve regression tests before adding more ship types.

| Priority | Finding | First change |
| --- | --- | --- |
| Blocker | A fresh checkout cannot build or load the required textures. | Reconcile dependency paths and package runtime data. See B1–B2. |
| High | Turrets start with indeterminate targets. Beams, construction jobs and UI can retain erased entities. | Initialize references, resolve them before use and stop dead ships from acting. See H1–H4. |
| High | Some moves can exhaust memory, grow the order tree indefinitely or block later commands. | Fix the template range and make failure a possible order outcome. See H5–H8. |
| High | Default frame timing performs an invalid conversion. Initialization can report success on failure. | Branch on the frame mode before division and check each fallible call. See H9–H10. |
| High | Resource growth can invalidate pointers. Vertex uploads can exceed the mapped buffer. | Stabilize resource storage and bound each upload. See H11–H12. |
| Gameplay | Frame rate, camera zoom and entity iteration order can change outcomes. | Use fixed simulation ticks, separate random generators and render after simulation. See G1–G4. |

**Reading guide** — [Verification](#verification) · [Build and launch](#build-and-launch) · [High-priority defects](#high-priority-defects) · [Gameplay and rendering](#gameplay-and-rendering) · [File-by-file notes](#file-by-file-notes) · [Comments](#comments) · [Naming](#naming) · [Refactoring order](#refactoring-order) · [Regression plan](#regression-plan)

## Verification

The following checks describe the original checkout before the H, G and B fixes.

I read the README first and traced startup, input, order execution, collision, combat, component deletion and rendering through the source. The original snapshot had no tracked test suite. I used Visual Studio 2022, MSVC 14.44, the Windows 10.0.26100 SDK, FXC, and temporary C++20 console programs. Build outputs and test fixtures were kept outside the checkout.

| Check | Result |
| --- | --- |
| Unmodified checkout, Debug x64 | MSBuild on `DirectX_Game.sln` failed with MSB3202 for all three sibling projects. Building `DirectX_Game.vcxproj` directly compiled both shaders and then failed with C1083 for ImGui. |
| Isolated project copy | With locally available ImGui 1.91.6 WIP, headers and libraries, Release x64 linked. Debug reached LNK1104 for `BoostCircularBuffer.natvis`. After supplying both Boost visualizers, Debug and Profile encountered local PDB toolchain errors LNK1101 and C1902. Direct compiler builds using their respective macros and runtimes linked with `/Z7` and `/DEBUG:NONE`. The stock Debug and Profile builds remain unverified. |
| Static analysis and compiler probes | Ran MSVC `/analyze:only` without the project's warning exclusions, checked standalone includes and explicitly instantiated dormant templates. Specific diagnostics appear below. |
| Shader checks | FXC compiled both Shader Model 5.0 entry points. The stage signatures matched. The pixel shader produced X3571 at line 333 and failed with strict warnings treated as errors. CPU sizes and shader offsets agreed for the light buffer. |
| Data and project inventory | Both JSON files parse. The star lists have 24 and 88 distinct entries respectively. Of 33 file references in the project, 19 are absent, including seven ImGui compilation units. I also checked the font's embedded name and copyright metadata. |
| Headless probes | Compiled against the project's headers. Movement probes used small, controlled systems. Combat and rendering probes used generated systems and ships, synthetic texture metadata and a stubbed texture upload. I initialized turret targets with `Weapons::Stop()` to isolate the later combat paths. No GPU, window or interactive session was required. |

**Evidence labels.** “Reproduced” means a compiler, build, or headless check showed the result. “Source” means the control flow or arithmetic demonstrates the issue. “Conditional” identifies an edge case or dependency on future data. I did not launch the graphical game or measure GPU performance. The missing texture assets prevented an end-to-end check of the actual artwork and on-screen effects. Input feel and the real atlas contents remain unverified.

**What already works.** In a generated ten-system fixture, all 90 ordered pairs of distinct systems produced connected routes ending at the requested destination. The longest observed route used four jumps. The current generator links each new system to an earlier one. The order tree also separates planning from execution, and the renderer subtracts the double-precision camera position before converting coordinates to floats. Preserve those properties when refactoring.

## Build and launch

### B1 · The repository depends on a particular workstation

**Fixed in B1.** `DirectX_Game.sln` now builds one x64 project with shared settings for all configurations. The repository pins source snapshots of ImGui and its backends, the DirectXTK WIC loader, RapidJSON and PLF Colony. C++20 formatting and standard containers replace fmt and Boost. The unused FW1FontWrapper renderer and obsolete project references have been removed. The ImGui debugger files are optional.

**Regression coverage.** `tests/run.ps1` builds the game, checks both compiled shaders and builds the tests through the same solution in a separate output directory. Running the optimized tests exposed a COM lifetime problem between graphics fixtures. The suite keeps COM initialized while DirectXTK reuses its cached WIC factory. The build instructions and source inventory are in `README.md`.

**Reproduced.** `DirectX_Game.sln:6–27` expects sibling projects for FW1FontWrapper, DirectXTK and fmt. `DirectX_Game.vcxproj:62–90,244–265,296–305` expects a specific ImGui directory layout, two Boost visualizers and machine-specific directories. `Engine.h:35–61`, `Utilities.h:7–20` and `ECS.h:2` embed absolute header or library paths. Changing the Visual Studio include paths alone cannot redirect absolute includes. `README.md:17–34` omits FW1FontWrapper and PLF Colony and mixes opening a project with building a solution.

**Original recommendation.** Choose one supported build entry point. Pin the dependencies and describe how to obtain them, including ImGui's backend sources. Use project-relative includes, project references or a shared property sheet for all three configurations. Make debugger visualizers optional. A fresh checkout on a machine without the author's directory layout should compile from the documented steps.

### B2 · Linking still leaves launch-time files missing

**Fixed in B2.** MSBuild stages the supplied texture pack, font and both JSON files under `Bin\<Configuration>` and compiles the shaders into its `Shaders` directory. `RuntimeFiles.h` resolves paths from the executable and reports JSON errors with the file and byte offset. Atlas loading checks the frame fields, bounds, unique names and 16 required regions before publishing sprite pointers. Texture loading compares the decoded image size with the declared dimensions. Game code uses checked lookups. Debug startup retries without the optional graphics debug layer if Windows reports it missing.

**Regression coverage.** `invalid_assets` in `tests/regression.cpp` rejects malformed JSON, missing fields, out-of-bounds frames, duplicates, absent regions and a metadata/image size mismatch. It checks that failed loads leave the atlas empty. `tests/run.ps1` launches the game with `--smoke-test` from an unrelated directory. It then uses a private copy without `Textures\warpmap.png`, with the intact build as the working directory. Corrupting that copy's settings verifies that the earlier error is reported first. The original build stays intact.

**Source and file inventory.** `Engine.h:2067–2082,2186–2223,2253–2273,2329–2376` and `Functions.h:885–899` open files relative to the process working directory. `Textures/` is absent. Required files include the `texture_atlas_1` PNG and JSON plus the `exp_1`, `missile_trail_1`, `warpmap`, `muzzle_flash` and `redbeamglow` PNGs. The project places shaders under `$(SolutionDir)Shaders` and executables under `Bin`. It has no step staging these resources, the font or the JSON alongside the executable.

A missing text file becomes an empty string. The loaders then rely on assertions and unchecked JSON member access. A missing texture can be logged as failed and subsequently reported as loaded. Looking up an unknown key with `operator[]` inserts a null pointer that sprite or effect code can dereference.

**Original recommendation.** Provide a documented source for distributable assets or a minimal test pack. Stage a complete runtime directory, resolve paths from a known root, and validate required keys and atlas bounds before spawning entities. Report the first failing path, parse offset or missing key and stop cleanly. Test launching from a different working directory and with one required file missing.

## High-priority defects

### H1 · A dead ship can fire a beam that outlives its turret

**Fixed in H1.** Dead ships skip their entire turn. A cleanup pass retires casualties after all entities step. Beams store the local mount offset and expire when either endpoint dies or disappears. `beam_lifetime` covers death before firing, mid-beam death and removal of the firing ship.

**Reproduced.** `ECS.h:1335–1338,1595–1609,1724–1727,1747–1758` marks a ship for removal, then processes its orders, weapons and drive before erasing components. `Classes.h:577–592` stores a raw `Turret*` in each beam. `Functions.h:633–645` checks the target and lifetime, then reads both the turret and origin ship without checking the origin.

With a zero-hull ship, ready turrets and a live attack target, one `Process_ECS()` pass produced two projectiles, one missile and one beam. The source ID was already invalid and the target ID was live after the pass. I stopped before the next invalid dereference. The same lifetime problem occurs if a ship dies partway through an existing beam.

**Original recommendation.** Stop processing a dead ship immediately. Resolve both ends of a beam before accessing either. Store the mount's local offset by value if it stays fixed, or resolve a mount ID through the live ship. Defer erasure to a consistent point in the tick and expire beams when their source disappears. Test both a kill on the firing tick and a kill midway through a beam.

### H2 · New turrets read an uninitialized target

**Fixed in H2.** New references start empty. A live-ID lookup rejects empty references, missing IDs and destroyed entities. Turrets clear their entire target on stop or invalidation. `idle_turret` exercises idle, assigned, stopped and destroyed targets.

**Source.** `Classes.h:10–17,613–631` gives `Entity_Ref::ptr` and `id` no defaults. The turret constructor at `Functions.h:487–497` omits `target_entity`. `ECS.h:1030–1034` reads its pointer before any attack order is required. Random memory can be interpreted as a target. `Entity_Ref::is_valid()` at `ECS.h:845–848` checks only whether the ID exists.

**Original recommendation.** Default every reference to `{nullptr, 0}` and reset both fields together, including at `ECS.h:1126–1129`. Prefer one lookup from a live ID to an entity over independently trusted pointer and ID fields. Never inspect a potentially stale pointer to determine whether it is safe. Spawn an idle ship and verify every mount stays untargeted until commanded.

### H3 · Construction and menus retain deleted targets

**Fixed in H3.** Construction and UI targets now retain entity IDs across ticks. Construction, sidebar text, menu actions and queued attack markers resolve the live ID before use. `lost_build_target` deletes a hull and creates a replacement, then checks that the builder and UI cannot act on it.

**Reproduced and source.** I removed a partially built ship through the normal component, ID and colony cleanup sequence. Its ID became invalid while both the builder's pointer and the context-menu optional remained set.

- `ECS.h:303–315,745–755,1549–1563` and `Functions.h:421–439` dereference a raw construction pointer during progress checks and sidebar rendering. A destroyed hull can leave the builder reading erased storage or modifying a new occupant of the slot.
- `Functions.h:1097–1120,1450–1467` checks whether the menu holds a reference, then reads its pointer. A target can die while the menu stays open.
- `Functions.h:1235–1253,1270–1274` draws every queued attack after ECS deletion. The active order may have been checked before its target died, and queued attacks may never have been checked. Deselecting the destroyed entity at `ECS.h:840–848` does not clear these references.

**Original recommendation.** Use the same live-entity lookup for construction, menus and markers. Resolve once per use, close stale menus, skip stale markers and fail or cancel the affected job. Test target removal and slot reuse with the builder or attacker still selected.

### H4 · Building in empty interstellar space can dereference null

**Fixed in H4.** The build shortcut and the constructor both check system containment before queuing or allocating. Existing remote construction inside another system is preserved. `construction_sites` verifies rejection without allocation and success exactly on the system boundary.

**Source.** `Functions.h:1646–1656` queues a build at the cursor with no location check. `ECS.h:995–1010` leaves `in_system_ptr` null outside all systems. Every Faustus template has an inhibition field (`Functions.h:971–973`). Building one reaches `ECS.h:1534–1538` and its field constructor unconditionally dereferences the system at `ECS.h:1442`. Engine exhaust and destruction also assume system membership at `ECS.h:550,1363`. MSVC reported C6011 at the latter site.

**Original recommendation.** Resolve and validate the construction site before allocating anything, then revalidate a queued request when it starts. Decide whether remote construction in a different system is allowed. Pressing `B` between systems should produce a clear rejection and leave entity counts unchanged.

### H5 · Constructed ships receive the minimum range twice

**Fixed in H5.** Built drives now copy all five template settings and reject invalid ranges before allocation. The parent move plans one intermediate leg at a time and checks progress. `bounded_jump_plan` verifies one child for 100 km, bounded travel across 0.55 AU and rejection of an empty jump interval.

**Reproduced.** `Functions.h:957–963` sets a minimum of 1,000 m and a maximum of 0.2 AU, or 29,919,574,140 m. `ECS.h:1525–1531` passes `min_range` for both arguments. The direct-jump interval at `Functions.h:127–134` becomes empty. The planner at `Functions.h:198–224` eagerly creates one child per 980 m.

In a test template with the Faustus range settings, a 100 km move produced **103 suborders**. At 0.2 AU the same loop would create about **30.5 million**. At the measured 160 bytes per `Order` that is roughly 4.9 GB before deque allocations. The larger case is an arithmetic estimate.

**Original recommendation.** Pass `max_range` at line 1530. Validate `0 <= min_range < max_range`, require positive progress, and plan only the next leg. Compare every drive field of an initially spawned and a newly built Faustus, then issue a long move to both.

### H6 · Jump inhibition can generate an endless chain of identical orders

**Fixed in H6.** Approach planning now traces back from the destination to the near safety boundary. Ships inside the margin go directly by sublight. A blocked approach cannot generate another approach. `inhibited_approach` covers both reported start distances, a tangent and overlapping fields.

**Reproduced.** When the drive rejects an inhibited destination (`ECS.h:1199–1211`), the recovery path at `Functions.h:306–341` intersects the attempted jump with the field radius plus 100 m and assumes element 1 is an approach point. `Vector2.h:634–651` returns both original endpoints when both are inside the expanded circle. The second point is then the rejected destination itself.

With a 5,000 m field at the origin, a ship at `(5050, 0)` and a destination of `(0, 0)`, the active order depth grew from 2 after three ticks to 11 after 21 ticks. The ship stayed at 5,050 m. Starting at 6,150 m instead produced the intended 5,100 m approach point. Repeating the failed jump grows memory and the recursive walks at `Classes.h:425–459` and `Functions.h:1018–1029`.

**Original recommendation.** If the ship is already inside the safety margin, approach by sublight. Otherwise calculate the first entry along the direction of travel, check the result count and reject any child that repeats its parent or makes no progress. The general overlap helper can also return fewer than two points. Test both starts, a tangent and overlapping fields.

### H7 · A mobile inhibitor tries to escape its own field

**Fixed in H7.** An active inhibitor affects other ships only. Planning and execution share the same query and check both ends while charging. Ships leave external fields towards their goal. `mobile_inhibitors` covers self-exclusion, disabled fields and activation during charge.

**Reproduced.** `Functions.h:135–181,794–798` includes the emitting ship in its own inhibitor query. At the field center the fallback uses ship heading. The field follows the ship, so it remains at the center after every escape. A test ship starting at `(30000, 0)`, facing positive X and ordered to `(30000, 10000)`, reached `(38050, 0)` after 4,100 ticks. Its distance to the goal increased from 10,000 m to about 12,838 m.

**Original recommendation.** Define the intended rule for self-inhibition. Either exclude the emitter or require it to disable the field or travel directly by sublight. Use one query for planning and final validation. Both `Functions.h:139–143,318–322` and `ECS.h:1199–1204` ignore the field's `active` flag. Recheck the origin while charging if fields can move.

### H8 · Unsupported moves can block the queue or access missing components

**Fixed in H8.** Moves validate the destination and capabilities before replacing a queue and again at execution. A failed leaf cancels its dependent plan. Engines and orders share the arrival tolerance. Unit-cost routes use breadth-first search with explicit no-path handling. `movement_failures` covers invalid and queued moves, engine-only and drive-only ships, missing links, disabled intersystem travel and a successful transfer.

**Reproduced.** A move to `(2 AU, 0)` in a single system of radius 1 AU, followed by a valid move, left both orders queued after 100 ticks. The first was still in progress with no children. `Functions.h:102–115,279–287` creates no plan outside systems, `Classes.h:474–479` marks execution in progress anyway, and `ECS.h:1367–1404` only polls for completion.

**Source.** Right-click accepts every spacecraft (`Functions.h:1393–1443`). The context menu accepts engines **or** a drive (`Functions.h:1139–1150`). The completion check dereferences both, sublight execution requires engines, and intersystem execution requires a drive (`Functions.h:282–287,357–369,448–461`). These are optional in `Classes.h:128–131`. Missing nodes and some rejected jumps have no failure path. A ship with `intersystem = false` still transferred in a headless node test (`ECS.h:1229–1246`).

**Original recommendation.** Validate capability and destination before clearing existing orders. Have planning and execution return an explicit success, waiting or failure result. Propagate failed children to the parent or replan with a limit. Use one arrival tolerance for engines and orders. Engines stop within a distance of `max_speed / 2` while orders require less than 10 m (`ECS.h:500–503`, `Functions.h:458–462`). Test an engine-only ship, a drive-only ship and an unreachable move followed by a valid one.

### H9 · The default frame cap produces an invalid duration

**Fixed in H9.** The limiter distinguishes uncapped, VSync and limited modes. Only a finite positive rate with a representable interval reaches the conversion. Startup validates both JSON documents before applying settings. `configuration` covers all three modes, extreme rates, malformed data, invalid dimensions, smoothing, system counts and star lists.

**Source.** `settings.json:6` ships with `fps_cap = 0.0`. `Engine.h:238,2344–2350` defines zero as uncapped but still computes `int64_t(1000000000.0 / fps_cap)`. On the usual floating-point path the quotient is infinite, outside the integer range. The conversion has undefined behavior even though `Render()` later skips the limiter at `Engine.h:2419–2454`.

**Original recommendation.** Compute a duration only for positive, finite, representable rates. Give uncapped and VSync their own modes. Reject invalid dimensions, a smoothing divisor below 1 for the current interpolation, nonpositive system counts and empty star-name lists. Zero systems reaches `Systems[0]` at `Functions.h:808,1014`. A negative count is converted to an unsigned reservation at `Functions.h:1841`. Empty lists make the random index bounds at `Functions.h:1719` invalid.

### H10 · Failed initialization is treated as success, and cleanup misses resources

**Fixed in H10.** Startup reports the failing Win32 or COM operation and error code. It uses the swap-chain buffer directly, checks shader and asset loads, and handles presentation failures and device loss. Scoped cleanup shuts down initialized ImGui backends before releasing input and graphics resources, including partial startup. `startup_failures` injects device creation failure, tries missing atlas metadata and shader files, and checks repeated cleanup. A headless Direct3D WARP test bound real resources and verified a zero final device reference count after unwinding. Windowed hardware presentation remains untested.

**Source and compiler diagnostics.** `InitializeWindow` returns `1` on both failure paths (`Engine.h:1885–1889,1915–1919`). For a `bool` this signals success to `Main.cpp:26–42`. DirectInput and Direct3D initialization repeatedly overwrite or ignore results and return true (`Engine.h:1929–1947,1981–2002,2067–2083,2179–2184`). A missing shader can lead directly to dereferencing a null blob. With the warning exclusions removed, analysis reported C6387 at `Engine.h:2002,2181`.

`Engine.h:1985–2002` creates a separate floating-point texture, then overwrites its pointer with the swap-chain buffer. At the configured resolution the first allocation represents about 100.5 MiB of texels if successful. `CleanUp` at `Engine.h:2295–2327` unacquires the input devices without releasing them and omits the vertex buffer, index buffer and depth-stencil state. Early returns bypass cleanup entirely.

**Original recommendation.** Return failure immediately with the operation name and error code. Use scoped COM owners, remove the extra texture creation, and initialize and shut down ImGui in a scope where its dependencies are live. Check presentation and device-loss results too. Simulate a missing shader and failed device creation, then verify clean exit and no live resources after shutdown.

### H11 · Texture maps can retain invalid addresses

**Fixed in H11.** Append-only deques keep addresses stable through loading. `ComPtr` owns each shader view. A shared limit covers atlas and animation textures, and binding uses each assigned ID. Startup also checks required regions. `texture_storage` loaded a synthetic 33-region BMP atlas between animations, verified every region pointer and all 32 WARP shader bindings, and rejected a 33rd texture of either type. A failed image load consumes no slot.

**Reproduced with synthetic data.** `Engine.h:182–189,2237–2261` stores pointers into vectors and reserves 32 elements for each. The GPU slot count limits textures, while a single atlas can have many more regions. On this MSVC build, inserting region 33 changed the address of region 1. The existing map still held the earlier address. The real atlas count is unknown because its JSON is absent.

**Conditional.** `Texture_Atlas` and `Texture_Animated` own raw resource views, release them in destructors and allow shallow copies (`Engine.h:1092–1197`). Reallocation of either owning vector can release resources still referenced by copies. IDs are allocated in load order but bound with all atlases first (`Engine.h:2277–2290`), which only matches the current loading order.

**Original recommendation.** Use stable handles or stable storage for assets and regions, and scoped ownership for views. Validate the combined texture count against the shader limit and bind by assigned slot. Reserve using the measured frame count only as an optimization. Test an atlas with 33 regions and mixed atlas and animation loading.

### H12 · A draw batch can overrun its mapped buffer

**Fixed in H12.** `draw_vertex_batches` derives the number of complete primitives from both buffer descriptors, verifies draw counts before narrowing, and checks `Map` before copying. Line submission checks pairs before culling. `draw_batch_limits` uses small WARP buffers and readback to verify exact capacity, one extra quad or line, an index-limited batch, vertex order and incomplete input. A failed second map causes no copy, unmap or draw for that batch.

**Conditional, high impact.** `Engine.h:1065–1086,1476–1482,2122–2156` uploads an entire dynamic vector without checking either the map result or the buffer size. The vertex buffer holds 4,194,304 vertices. A larger line or quad batch copies beyond that capacity. A failed `Map` leaves no usable destination even for a small batch.

**Original recommendation.** Check the result before copying, unmap only on success, and split batches at complete pairs or quads within both vertex and index limits. Check before narrowing draw counts to `UINT`. Exercise exact capacity, one primitive over, and an injected map failure with a small test buffer.

## Gameplay and rendering

### G1 · Simulation speed follows frame rate

**Fixed in G1.** Simulation runs at 60 ticks per second. A frame consumes input once, runs up to eight ticks, then submits geometry and the GUI once, even when no tick is due. Resuming clears elapsed time and the fractional remainder. `fixed_tick_timing` verifies identical movement, drive recharge and beam damage over one second at 30, 60 and 144 FPS, as well as a stall and a clock reset.

**Source.** `Main.cpp:47–69` runs one simulation step per rendered frame. Velocity, acceleration, charge, reload, lifetime, build progress and animation advance per call (`ECS.h:461–528,1026–1027,1175–1182,1549–1563`, `Functions.h:499–509,633–642`, `Engine.h:1484–1502`). A 600-tick projectile lasts 10 seconds at 60 FPS and 5 seconds at 120 FPS. Changing a graphics setting changes gameplay.

**Original recommendation.** Introduce a fixed simulation tick with bounded catch-up. The existing `60.0f` factors suggest 60 Hz as a starting point. Process input edges once, update zero or more ticks, then draw once. Clear accumulated time on resume. Verify identical travel, recharge and combat over the same simulated interval at 30, 60 and 144 rendered FPS.

### G2 · Zoom changes weapon damage

**Fixed in G2.** World generation, combat and cosmetic effects have separate random generators. Each random draw names its stream. Projecting onto a zero axis now returns zero deterministically. `zoom_independent_combat` repeats the seeded grid-ship trial below. At zoom 1 and 10 it produced 12 and 0 exhaust particles respectively, with identical beam endpoints and 162 damage in both cases on MSVC. The world generator state was unchanged.

**Reproduced.** `Utilities.h:118–134` supplies one generator for everything. `ECS.h:387–405,543–552` switches between icons and sprites based on zoom. Normal sprites consume random samples for exhaust. `ECS.h:1108–1114` then draws beam endpoints from the same generator, and `Functions.h:642–675` uses those offsets for real hits.

To reproduce on this MSVC build, keep the first two grid ships stationary. Restore `std::minstd_rand` state `1983275292` before each trial, set the camera zoom, then run `Drawable::Draw()` and `Engines::Step()` for the first ship. Target the second ship at 1,000 HP, set only the beam turret ready, call `Weapons::Step()` and advance that beam until it expires. Each trial had 299 live beam updates.

| Camera zoom | Exhaust particles | First local aim offset | Damage |
| --- | ---: | --- | ---: |
| 1 | 12 | `(0.429152, 0.225355)` | 139 |
| 10 | 0 | `(0.442467, -0.0922881)` | 162 |

**Original recommendation.** Give combat, world generation and cosmetic effects independent random streams. Keep cosmetic random draws out of gameplay decisions. Run this pair as a repeatable test with an explicit seed and require identical aim and damage.

### G3 · Updating and drawing in colony order mixes two ticks

**Fixed in G3.** Ticks finish movement and jumps before ordnance and weapons, then remove casualties. Once per frame, picking sees the resulting positions and every drawable selects its sprite before systems submit geometry. Animations start at frame zero, including when a frame is drawn before any tick. `scene_snapshot` checks a visible animated node, matching hull, turret, hit-test and beam light positions, empty draw queues during simulation and equal damage off camera.

**Reproduced.** `ECS.h:911–951,1567–1614,1747–1763` processes a star system before later-created ships. It queues their hulls before the ships move, then their weapons and UI can use newer positions. In a headless pass the first hull's queued center was at camera-relative X = 0 and its updated center was X = 10. Off-camera systems already advance ordnance before the visibility check. Preserve that behavior.

There is also a first-frame hazard. `Engine.h:1504–1509` initializes animations at negative speed, assuming advance always precedes rendering. A system can enqueue a visible animated child before its first `Drawable::Draw()`. At speed 1 that means indexing frame −1 at `Engine.h:1621–1624`. This depends on initial visibility.

**Original recommendation.** Separate simulation, removal and draw submission into passes. Start on a valid frame and explicitly control the first advance. Use one position snapshot for hulls, turrets, lights, outlines and picking. Test a visible animated node on its first tick and compare outcomes with the camera far away.

### G4 · Combat crosses system boundaries

**Fixed in G4.** Combat requires two distinct live ships in the same system. Orders do not pursue through nodes. Weapon speed and lifetime still limit travel, with no new distance cap within a system. Shots, missiles and beams expire if either endpoint leaves the launch system or dies. Projectiles and missiles test the full segment against the current hull pose before expiring, including the last tick. `local_combat` covers both transfer directions, all weapon types, self-target rejection, circular and rotated polygonal collisions, and misses.

**Reproduced.** `Functions.h:1112–1123,1434–1443` and `ECS.h:1030–1046` accept the target without checking for self-targeting or system membership. `Functions.h:481–483,530–545,633–675` treats continued existence as sufficient. After transferring the target through a node, I could fire all three weapon types from the old system. With both beam offsets set to the target center, the first update reduced the remote hull from 1,000 to 999.

**Original recommendation.** Define the range and pursuit rules explicitly. For system-local combat, check at command issue, firing and each guided or sustained update. Cancel or replan when either participant jumps. Reject self-targets unless deliberately supported. For fast projectiles and missiles, test the swept path against the target, since `Functions.h:501–520,557–585` tests only the final point and expires the last tick before collision.

### G5 · Cancellation leaves an unfinished, usable ship

**Fixed in G5.** Canceling a job or losing its builder marks the unfinished hull for normal removal. Cleanup resolves builder deaths after impacts and before removing any ship. A partial hull is visible and vulnerable, with commands, engines, weapons, jumps, construction and inhibition disabled. Construction adds structure up to the template maximum while preserving combat damage. `construction_lifecycle` tests cancellation, a lethal hit on the final construction tick, disabled capabilities, progress, damage and completion.

**Reproduced.** `Functions.h:435–439` clears the builder's pointer only. After one construction tick and `Clear_Orders()` the hull was still live and under construction, with no tracking builder. Builder destruction also lacks a construction cleanup hook (`ECS.h:1648–1670`). `Entity::Step` and command handlers do not gate actions on `under_construction`. In the Faustus path, a partial hull already has engines, weapons, an active field and its own constructor.

**Original recommendation.** Choose what survives cancellation or builder loss. Either queue the partial hull for normal removal or support an explicit suspended and resumable job. Restrict its actions and field until completion. Keep construction progress separate from combat HP if damage should have an independent effect.

### G6 · Window closure, pause and focus need one consistent path

**Fixed in G6.** The loop drains messages before running a frame, stops on close or quit and waits for messages during pause or focus loss. Escape and Alt+F4 use the same close path. P pauses and Space resumes. Lost or failed input clears pending edges and motion, and held buttons require a fresh press. `window_and_input` drives a message-only Win32 window through close, pause, repeated keys, focus changes and destruction. It also checks failed device reads and release suppression. Physical-device focus switching remains unverified.

**Source.** `Engine.h:2457–2481` clears `running` only on Escape. Title-bar close can destroy the window while the main loop keeps going. `Main.cpp:47–75` handles at most one message per frame, ignores `WM_QUIT`, can run another frame after destruction, spins while paused and waits for console input at exit. `Functions.h:1532–1558` posts `WM_DESTROY` directly and the `C` key blocks on `std::cin.ignore()`. Pause uses `P` and resume uses Space.

**Original recommendation.** Drain messages, request closure through `WM_CLOSE`, post quit on destruction and stop before the next update. Wait for messages while paused. Remove or debug-gate both console waits. Handle failed input reads at `Engine.h:2503–2508,2570–2575` so stale motion or key states are not replayed after focus loss. Test Close, Alt+F4, Escape, pause and focus changes.

### G7 · Picking and UI use different camera states

**Fixed in G7.** Input now retains raw pixels until after panning and zoom smoothing. Keyboard commands, picking and drawing share that frame’s world point. Menus store the original world destination and a separate pixel anchor. Release recomputes drag bounds, including reverse drags with no intermediate frame. The window uses the configured client size with resizing, maximize and Alt+Enter disabled. `camera_picking` checks the 62.5 m discrepancy, selection, UI capture, wheel anchoring, zoom bounds, fixed window style and a delayed menu move.

**Source and probe.** `Main.cpp:60–64` and `Engine.h:2545–2567` compute the cursor's world point before `Functions.h:1288–1317` updates the camera. With the smoothing factor 8, zoom moving from 1 toward 2 and a cursor 500 px from center, one step changed the corresponding world X by 62.5 m. The click still uses the earlier point. Drag selection also uses the last held-frame rectangle on release (`Functions.h:1312–1325,1477–1517`). Context-menu actions reconvert a stored pixel later (`Functions.h:1130–1150`).

**Original recommendation.** Keep raw pixels, update the camera, then compute world coordinates once for the frame. Record the clicked world point when opening a menu. Recompute the final drag extent on release. Handle window size changes consistently across the swap chain, viewport, projection, UI and hit tests, or use a fixed-size window. `Engine.h:1897–1908,2038–2046,2457–2481` currently creates a resizable window without updating these dimensions.

## File-by-file notes

These are additional findings and smaller refactorings. Where a point depends on intended game rules, the recommendation calls out the decision.

### `Main.cpp` and `Engine.h`

- **Startup.** Remove `#pragma once` from `Main.cpp:1`. Extract the repeated console setup at lines 10–22 into an optional diagnostics helper. Return a failure status when initialization fails. `Main.cpp:75` returns the last message's `wParam` even though the loop does not stop on a quit message.
- **Input.** Extract the duplicated key transition and hold logic at `Engine.h:2511–2540,2576–2600`. Hold time uses a rolling average, initially zero, instead of elapsed time. Route GUI input consistently. `WndProc` never forwards window events to ImGui, mouse events are partly synthesized, and `Functions.h:1530–1658` does not respect keyboard capture. Avoid sending the same event twice if adding backend forwarding.
- **Camera.** Clamp zoom to a finite positive interval before computing projection, inverse transforms and cursor anchoring (`Engine.h:693–723,2483–2501`, `Functions.h:1288–1296,1541–1548`). A fixed 0.001 cutoff also clears `zoom_changed` on the final snap. Base the flag on the actual old and new scales.
- **Geometry batches.** `Engine.h:779–805` subtracts one from an unsigned size before checking for an empty strip. Return early for fewer than two points and share one expansion template for vertices and colors. `Linelist::Enqueue` at lines 1744–1803 assumes paired vertices, either one color or one per vertex, and no alpha mode. Enforce those constraints. Odd vertex counts can read past the end, and a visible alpha list leaves its destination pointer null.
- **Resource cost.** The current buffers reserve 192 MiB for vertices and 24 MiB for indices (`Engine.h:2122–2156`). The temporary index vector reserves six entries and appends 6,291,456. Immediately reserve the full count or generate a smaller reusable batch. Size the final design from measured peak use. These figures come from the buffer descriptions.
- **Lighting.** `Engine.h:842–908,1835–1841` uploads fields that some constructors leave indeterminate. A point light omits `position2`, `direction` and `cone_exp`, and a tube omits the latter two. Initialize all fields explicitly. Disabled missile trails pass zero falloff (`Functions.h:566–568`), yet construction computes `1.0 / falloff_exp` before testing `disabled` (`Engine.h:1805–1831`, C4723). Skip disabled lights early. `Effect::Step` at lines 1852–1861 moves only the sprite, so future moving lit effects will leave the light behind.
- **Overlapping responsibilities.** `Sprite::Enqueue` and `Sprite_Translatable_Only::Enqueue` at `Engine.h:1591–1742` differ mainly in glow handling. Preserve the specialized transforms and share culling, frame lookup, UV generation and quad submission. Keep one corner-transform helper with a coordinate origin. Test rotation and large world positions before optimizing it.
- **Dead paths.** `draw_string_deferred` at `Engine.h:989–992` has no callers. If ImGui owns text, retire the deferred text queue, conversion helpers and FW1 dependency together. This also removes the byte-by-byte conversions at lines 1367–1377, which cannot reliably preserve names like `Boötis`. Format the instance handle as a pointer at line 1868 to avoid the x64 truncation flagged by C4311 and C4302.

### `Classes.h` and `ECS.h`

- **Entity lifetime.** Replace the unbounded `while (true)` searches at `ECS.h:424–442,1263–1313,1340–1357,1445–1459` with a shared system attach/detach operation. For these vectors, `std::erase` returns a count that can be checked against one. Missing membership currently walks past the end. Keep the system pointer and all membership lists consistent on every transfer.
- **Order state.** `Classes.h:405–423` stores both a freely supplied `Order_Type` and a variant. A mismatch can make `std::get` in `Functions.h:1191–1244` fail. Derive the type from the payload, or use typed factories. Replace the four visitor classes at `Classes.h:342–403` with small visitors where that shortens the call site. Add a fallback to `get_order_state_string` at lines 318–340 (C4715) and remove unreachable `break` statements after returns.
- **Cancellation.** `ECS.h:1367–1427` caches a leaf pointer that can become invalid after erasing or clearing orders. It is normally refreshed before the next use. Pass the executing order into its handler and keep the leaf pointer local. Make the queue private so callers cannot bypass cancellation. `jump_intrasystem::is_finished` mutates the tree despite its query-like name.
- **Templates.** `ECS.h:1463–1545` ignores template maximum HP and starting drive charge, hard-codes a 556 × 442 collision basis and always uses the same icon. A fixture requesting 2,500 maximum HP and 20 charge produced 1,000 and 0. Use the template by const reference and declare any intentional build-time overrides.
- **Weapons.** `ECS.h:1497–1521` computes `damage` values of 25, 30 and 400 but passes them as `reload_time_arg` (`Functions.h:487–496`). Actual damage is 10, 10 and 1 per hit or beam tick (`ECS.h:1057–1062,1086–1089,1111–1114`). The grid uses reloads of 30, 30 and 480 ticks. Decide the desired balance and give damage and reload separate named fields in a shared weapon definition.
- **UI.** `Classes.h:19–25` computes menu width before settings load. A probe found it remained zero after setting width to 3,540. Compute it during layout or rely explicitly on auto-sizing. At `ECS.h:635,653,702,755` and `Functions.h:1104` pass names through `TextUnformatted` or a fixed `"%s"` format so a percent sign in data remains literal. Give order tree nodes stable IDs independent of changing or identical labels (`ECS.h:558–605`).
- **Per-tick work.** `ECS.h:537–555` emits exhaust even when stationary, provided the main sprite is active. The 100-ship grid produced 1,200 particles in the first tick. Decide whether idle thrust is intentional, then budget cosmetic work separately. In `ECS.h:860–907` separate advancing elements from removing expired ones so predicates only inspect state. Avoid copying collision polygons for debug outlines at lines 1616–1631.

### `Functions.h`

- **Routing.** `find_route` at lines 19–100 scans the full unvisited set each step. Each edge costs one, so breadth-first search gives shortest hop counts in `O(V + E)` instead of `O(V² + E)`. Preserve the documented convention that the route excludes the origin and includes the destination. Distinguish an empty successful route from no route.
- **Conditional route failure.** The normal caller handles same-system moves and generation currently connects systems. Directly calling `find_route(A, A)` or using a disconnected graph can nevertheless follow a null predecessor forever while appending to the route. Expanding an unreachable node can also add one to `INT_MAX`. Validate endpoints and connectivity, and check `find_if` against the end at lines 260–264. Use the same route-to-orders loop for direct and multi-hop travel.
- **Fleet command.** The `A` shortcut at lines 1613–1621 uses `size() - 1`. When system zero has no ships, unsigned subtraction wraps and the loop indexes an empty vector. Iterate from index 1 while `i < size()`, pairing `i - 1` with `i`. Test zero, one and two ships, including after all ships leave the first system.
- **Spawning.** Lines 703–752, 824–869 and 906–949 contain the same 42 polygon points. The middle copy is unused and only the grid shifts Y by 8 px. Thus an initially spawned and constructed Faustus can have different hitboxes. Keep one polygon definition and one factory, with explicit overrides for grid-specific equipment. Verify alignment against the artwork when available. Convert and cache the polygon once per template.
- **Generation.** Lines 1821–1917 sort every existing system for each candidate even though only two neighbors are needed. Track the nearest two in a pass. Bound placement retries and give a useful error or expand the region. For example, with five requested systems the allowed square has a half-width of about 2.53 AU. Four accepted centers near `(±1.26, ±1.26)` AU can cover the entire square with their 2.5 AU exclusion zones. This is a geometric edge case. The default ten-system fixture completed. `name_system(true)` at lines 1710–1735 also needs an exhaustion policy if enabled. Current callers use `false`.
- **UI and debug paths.** The demo window is forced open every frame (`Functions.h:1276–1277`). Keep its open flag across frames and make it opt-in. Combine the two explosion handlers at lines 1560–1611, and use one command-issuance path for menu and mouse actions. At lines 688–693 the beam sets white and immediately restores the old color without enqueuing a draw. Remove the dead assignments or deliberately submit both layers.
- **Feature status.** `colonize` at lines 372–393 only logs and always returns false. If enqueued, it would occupy the active slot forever. Keep it unavailable until implemented or return an explicit unsupported result. Replace `"attack order string"` at lines 466–469 with a safe target description.

### `Vector2.h`, `Matrix.h`, `Rect.h` and `Utilities.h`

The following probes distinguish dormant API problems from failures in the current game build.

| Location | Observed behavior or risk | Suggested change |
| --- | --- | --- |
| `Vector2.h:10–16,48–74,382–392` | Local default coordinates can be indeterminate. Normalizing or resizing zero divides by zero. A zero projection axis consumes random numbers. | Initialize coordinates. Define a deterministic zero-vector policy, constrain fractional operations to floating-point types and test coincident points. |
| `Vector2.h:342–366` | Both the documented unsigned and signed angle helpers returned −90° from `(1,0)` to `(0,-1)`. | Keep one signed implementation. Return its absolute value for the unsigned magnitude. State the orientation convention. |
| `Vector2.h:394–441,488–515,731–746` | A zero-length segment at the origin reported a hit on a circle at `(3,4)` of radius 1. Its distance to the center was NaN instead of 5. | Share the guarded closest-point calculation at lines 445–484. Treat a degenerate segment as a point and compare squared distance to squared radius. Handle degenerate infinite lines explicitly. |
| `Vector2.h:688–695` | Scaling a direction drawn from a square biases angles toward diagonals. A uniform radius puts more points per unit area near the center. | If uniform area is intended, use uniform angle and sample squared radius uniformly between the squared bounds. Otherwise document the intended distribution. |
| `Matrix.h:9–45,168–171,208–211,234–242` | With identity `I`, the first diagonal entries of `2 - I` and `2 / I` were −1 and 0.5. Both overloads reverse the operands. Inverting scale `(0,1)` yielded infinity. | Remove unused scalar-left operators or implement their declared order and define division semantics. Use named identity and zero factories, initialize defaults and reject singular inverses. |
| `Rect.h:25–40,127–143` | Instantiating `DoubleRect::get_intersection_with_rect` produced C2440. There is no constructor accepting four scalar arguments. | Construct `Rect<T>{{left, top}, {width, height}}`. Test disjoint, touching and overlapping rectangles. |
| `Rect.h:77–115,147–220` | `{{10,10},{-10,-10}}` contained `(3,4)` but missed the segment `(-2,4) → (12,4)`. Only some methods normalize bounds. | Compute canonical bounds once. Document half-open containment, positive-area overlap and the desired rule for a touching segment. |
| `Utilities.h:78–98,214–236` | The moving average divides by the sample count when empty. The custom assertion helpers log and continue even when the message says “Aborting”. | Return an optional or a defined initial value. Remove unused macros, make fatal behavior real, or name the helpers as logging functions. |
| `Matrix.h:9`, `Vector2.h:34,743`, `Engine.h:1380–1383` | Standalone matrix compilation failed with C2079. Instantiating vector string conversion or standalone segment distance exposed unqualified `to_string` or `clamp` (C3861). `choose(vector<int>)` failed deduction with C2672. | Include `<array>`, `<algorithm>` and other directly used headers. Qualify standard functions. Give both random-index arguments the same unsigned type after checking for an empty vector. |

### `VertexShader.hlsl` and `PixelShader.hlsl`

- **Verified layout.** `Engine.h:994–1018,1199–1223,2107–2119` agrees with `VertexShader.hlsl:1–35` and `PixelShader.hlsl:1–21,231–243`. A vertex and one light are each 48 bytes. The light count begins at byte 49,152, making the pixel constant buffer 49,168 bytes. Add size and offset assertions and share the stage interface and limits where practical. The vertex shader receives camera-relative positions. Document the matrix upload and transpose convention before changing either side.
- **Numerical edge cases.** `PixelShader.hlsl:245–261` computes a length and squares it despite the “avoid a sqrt” comment. Use `dot(wv, wv)` and a zero-length fallback. Lines 297–340 take reciprocals at potentially zero distance and normalize a possibly zero vector. Set a minimum attenuation distance and define the light-center case. Clamp the remapped spotlight dot product with `saturate` before `pow` at line 333. FXC flagged this expression with X3571. Its visual impact remains unverified.
- **Maintenance and cost.** The 32 declarations and cases at `PixelShader.hlsl:23–229` match the current CPU limit. Generate or share the mapping while retaining Shader Model 5 compatibility. The default silently samples texture 0. Prefer a diagnostic for invalid IDs. Profile the loop at lines 289–347 with many lights before changing it. It runs per lit pixel and the CPU silently drops lights after 1,024.

### Project files, settings and documentation

| Files | Review notes |
| --- | --- |
| `DirectX_Game.sln`, `DirectX_Game.vcxproj` | B1 removed the old performance sessions, sibling projects and repeated settings. The common build uses the default x64 instruction set and buffer checks. B2 stages assets with the native Visual C++ copy items. |
| `DirectX_Game.vcxproj.filters`, `DirectX_Game.vcxproj.user`, `DirectX_Game.vcxproj.vspscc`, `DirectX_Game.vssscc` | The filters now list the dependencies, test harness and runtime files. The original empty user file and legacy binding files remain tracked. The solution no longer references Team Foundation. |
| `settings.json`, `stars.json` | Both files are syntactically valid. Document units, allowed ranges and the three frame modes. The default 3,540 × 1,860 window can exceed smaller desktops. Bound it to the available work area or choose a portable starting size. Preserve UTF-8 names when changing text handling. |
| `README.md` | Update lines 7–15 to distinguish supported orders from colonization stubs and explain that weapon behavior is still coded in C++. Add the actual controls, including Shift queueing, `B`, `S`, `P` and Space, and label test shortcuts. B1 and B2 documented the build, shaders, asset layout, working directory and tests. |
| `LICENSE`, `arial.ttf` | The project carries an MIT notice. The bundled Arial 7.00 font identifies The Monotype Corporation in its own metadata. Verify and record the font's distribution terms before applying the blanket statement at `README.md:58` to it. An alternative is an explicitly redistributable font with its notice or a documented system-font fallback. |

## Comments

The main gap is at the boundaries between systems. A reader can see individual assignments, but must trace several headers to learn when an entity is safe to use, which order owns a component, and whether a position is local, world or camera-relative.

| Action | Where | Recommended edit |
| --- | --- | --- |
| Keep | `Engine.h:25,585,1411–1413`, `Functions.h:19–20` | Preserve the incomplete-type constraint, fixed-transform optimization, coordinate ranges and route endpoint convention. These explain choices that are easy to break. |
| Add | `ECS.h:1367–1427`, `Classes.h:425–479` | Describe the order lifecycle once. The first active leaf executes once. Later ticks poll it. When it finishes, the next sibling runs or the parent resumes if the child queue is empty. Specify what cancellation must undo. |
| Add | `ECS.h:148–182,1567–1609,1648–1758` | Document who owns entities versus who indexes them, when references expire, and the intended update and draw sequence. Keep the warning at line 1744 until erasure is encapsulated. |
| Add | `Functions.h:135–224,306–341` | State the range units, why a safety margin is needed and the progress condition for a smaller move. Document the order of the overlap points if callers depend on it. |
| Condense | `Vector2.h:121–302,443–515`, `Rect.h:78–134` | Replace repeated operator parameter blocks and arithmetic narration with a short contract for exact equality, numeric types, zero inputs and boundary inclusion. Preserve any attribution notices. |
| Condense | `Functions.h:27–97,421–432`, `Classes.h:32–58`, `Main.cpp:5–10,47–52` | Drop comments that echo initialization, simple selection methods, return values and redundant headings. Explain the routing cost model and construction completion signal once. |
| Correct | `Engine.h:2104,2335`, `ECS.h:306,1489`, `PixelShader.hlsl:249–258` | The pixel buffer is 49,168 bytes, settings come from JSON, the build target drives progress, crew comes from the template, and the current shader uses `length`. Remove obsolete claims. |
| Remove | `ECS.h:379,1387–1391`, `Engine.h:1845–1848,2313`, `Functions.h:1038,1838`, `PixelShader.hlsl:264–268` | Delete commented-out code once the behavior is settled. Retain the reason for skipping a render-target clear at `Engine.h:2393` if full coverage is guaranteed. |

For example, the warning above `Clear_Orders` could become a short explanation of the invariant.

> Cancel the active leaf before discarding the queue. It may still own an engine destination, a jump request, a construction job or a weapon target.

## Naming

Prioritize names that expose **units, ownership and side effects**. Use one convention in new code, for example `PascalCase` for types and `snake_case` for functions and variables. Apply these changes as the affected code is touched. Preserve public JSON keys or add an explicit migration.

| Current name and location | Suggested name | Reason |
| --- | --- | --- |
| `AU`, `NS_IN_SEC`, `MAX_QUAD_INSTANCES` · `Engine.h:8–10` | `meters_per_au`, `nanoseconds_per_second`, `max_quads_per_batch` | The first two are conversion factors. The third counts indexed quads. |
| `position_leading`, `zoom_leading`, `scaling` · `Engine.h:675–685` | `target_position`, `target_world_units_per_pixel`, `view_size_world` | A larger zoom value shows more world. The names distinguish the target from the actual view. |
| `Light_HLSL`, `PS_constant_buffer` · `Engine.h:1199–1223` | `GpuLight`, `pixel_shader_constants` | Distinguish the packed CPU upload data from the Direct3D buffer object. |
| `num_ver_steps`, `animated_arg` · `Engine.h:1175–1178,2242–2250` | `frames_per_row`, `looping` | The first is derived from width. The flag controls looping. |
| `Drawable::Draw`, `Spacecraft::Step` · `ECS.h:369–422,1335–1338` | `update_visual_state` plus `enqueue_sprite`, `is_destroyed` | One mixes state changes and submission. The other only checks hull points. |
| `Entity_Ref`, `Valid_ids` · `Classes.h:10–17`, `ECS.h:359–364` | `EntityHandle`, `live_entity_ids` | Distinguish a checked, non-owning reference from entity storage. |
| `Constructor`, `entity_under_construction_ptr` · `ECS.h:303–319` | `ShipBuilder`, `build_target` | Identify the gameplay role and leave room for a validated handle. |
| `weapon_type_arg`, `weapon_name_arg`, `position_offset_local_arg` · `Classes.h:77–83` | `weapon_type`, `weapon_id`, `mount_offset_local` | These are stored template fields. `Weapon_Name` is a model identifier. |
| `damage` · `ECS.h:1499–1521` | `reload_ticks` if preserving current behavior | The call consumes a duration. Keep actual damage separate. |
| `get_current_order`, `Unopened` · `Classes.h:425–435`, `Engine.h:145–148` | `active_leaf`, `Pending` | Describe nesting and the pre-execution state. |
| `jump_intrasystem::is_finished` · `Functions.h:306–348` | `poll_jump` or separate `try_plan_approach` | The current method can enqueue more work. |
| `GetRotationMatrixY`, `TransformVector` · `Matrix.h:289–305` | `rotation_2d_rad`, `transform_point` | This rotates in the XY plane. Translation is applied to a point. |
| `get_rotated`, `rotate` · `Vector2.h:76–95` | `rotated_deg`, `rotate_deg` | These take degrees while most simulation rotations use radians. |
| `magnitudes` · `Engine.h:253`, `stars.json:2–27` | `greek_letter_names` internally | The entries are names used to prefix constellations. |

## Refactoring order

1. **Small, isolated edits.** Initialize references and light fields, fix range and timing arguments, guard empty collections, reserve the index count correctly, remove the unused polygon, and fix dormant template errors. Use `const auto&` for templates, turret definitions and polygons that are only read. Accept selection batches by const reference or span (`Classes.h:42–58`).
2. **Remove duplication around tested behavior.** Share ship creation, system membership updates, command validation, closest-system search, key transitions and sprite submission. Give each operation a single place to enforce its invariants.
3. **Make the headers safe to reuse.** `Main.cpp` currently includes `Functions.h → ECS.h → Classes.h → Engine.h → Rect.h → Matrix.h → Vector2.h → Utilities.h`. `ECS.h` lacks an include guard. Many headers define non-inline free functions, globals and static data members. A second game translation unit can produce multiple definitions even with include guards. Move implementation and storage to small source files, keep templates in headers, and use direct includes. Start with math and order planning so tests can run without DirectX or ImGui.
4. **Separate simulation and presentation.** Introduce explicit tick, destruction and draw phases with separate random streams. Keep camera-relative conversion in the renderer. Measure before replacing containers or rewriting the ECS.

## Regression plan

| Test group | Acceptance criteria |
| --- | --- |
| Clean build and launch | A documented clean build stages assets. All supported configurations load their shaders. Missing or malformed data produces one useful diagnostic and a clean exit. |
| Entity lifetime | Destroy the shooter, target, builder and partial hull separately. Reuse an entity slot. No stale beam, job, queued marker or menu touches erased storage. A zero-hull ship takes no action. |
| Construction and travel | Compare spawned and built attributes. Test 1,000 m, maximum range, 0.2 AU, an off-system site, a disabled drive and an invalid move followed by a valid one. Queue size stays bounded. |
| Inhibition and routing | Cover the 5,050 m and 6,150 m starts, self-fields, overlapping and disabled fields, identical endpoints, no path and multiple hops. Every move progresses, waits for an explicit condition or terminates with a reason. |
| Combat and timing | Repeat a seeded fight at both zoom levels and several render rates. Aim, damage and positions match at the same tick. A jump ends system-local targeting. |
| Math, rendering and UI | Compile each public header and instantiate the reviewed templates. Test zero lengths, signed angles, negative rectangles, first-frame animation, 33 regions and a batch boundary. Verify picking during zoom, resizing, focus loss and all exit paths. |

The 20 regression groups and the launch checks cover the fixes above. Longer seeded combat trials with many ships and interactive checks with hardware graphics and input devices remain open.
