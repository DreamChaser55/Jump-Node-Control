# Jump Node Control code review

The original review covered all 22 tracked files at `34343f4` on `main`, including 8,981 lines of C++ and HLSL. Source locations, reproduction results and original recommendations refer to that snapshot. Each completed section starts with the implemented fix and its regression test.

**Progress** — The 12 high-priority defects, 7 gameplay and rendering issues and 2 build and launch issues are fixed. The remaining review findings, refactorings and regression work are recorded as R1 through R45 on `fix/high-priority-defects`. Each R entry corresponds to one commit. Interactive hardware checks remain manual.

## Verification after the fixes

- A clean copy of the R44 sources built both shaders, the game and its test executable in x64 Debug, Profile and Release. All 55 test groups passed in each configuration, including 11 standalone math and navigation groups. The build omitted optional debugger visualizers and used no project-local Arial file.
- Each configuration passed the hidden WARP launch from an unrelated directory, the missing-texture check and the malformed-settings check. The tests also read back shader pixels and compare the compiled shader interface against C++ offsets.
- `seeded_fleet_combat` compared a 100-ship fight over 600 simulation ticks. Ten one-second snapshots of hull points, world positions and beam aim were identical for zoom 1 and 10 at simulated frame rates of 30 and 144 FPS. The test updates visual state without presenting frames.
- At 30, 60 and 144 rendered frames per second, the same one-second scenario advanced 120 m, gained 60 drive charge points and dealt 60 beam damage. The seeded zoom comparison dealt 169 damage in both views after R14 aligned the collision polygon. It originally dealt 162 in each view after G2. The scene test checked queued vertex positions and lights before GPU submission.
- The window test uses a message-only Win32 window. The pointer test feeds raw pixels through the camera and selection handlers. R45 also exercises hidden hardware rendering and initializes DirectInput. A visible playthrough is still needed to evaluate physical input, focus changes and fullscreen presentation.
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

**Fixed in B2.** MSBuild stages the supplied texture pack and both JSON files (R33 removed the separate font) under `Bin\<Configuration>` and compiles the shaders into its `Shaders` directory. `RuntimeFiles.h` resolves paths from the executable and reports JSON errors with the file and byte offset. Atlas loading checks the frame fields, bounds, unique names and the required regions before publishing sprite pointers. Texture loading compares the decoded image size with the declared dimensions. Game code uses checked lookups. Debug startup retries without the optional graphics debug layer if Windows reports it missing.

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

**Fixed in H10.** Startup reports the failing Win32 or COM operation and error code. It uses the swap-chain buffer directly, checks shader and asset loads, and handles presentation failures and device loss. Scoped cleanup shuts down initialized ImGui backends before releasing input and graphics resources, including partial startup. `startup_failures` injects device creation failure, tries missing atlas metadata and shader files, and checks repeated cleanup. A headless Direct3D WARP test bound real resources and verified a zero final device reference count after unwinding. R45 verified the hidden hardware launch and the call to `Present`. Visible display output still needs an interactive check.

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

**Fixed in G2.** World generation, combat and cosmetic effects have separate random generators. Each random draw names its stream. Projecting onto a zero axis now returns zero deterministically. `zoom_independent_combat` repeats the seeded grid-ship trial below. At zoom 1 and 10 it produced 12 and 0 exhaust particles respectively, with identical beam endpoints and 162 damage in both cases on MSVC at G2. The corrected collision polygon in R14 gives 169 damage in both views. The world generator state was unchanged.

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

The R entries track follow-up changes, one per commit. Earlier fixes are identified by their original B, H or G numbers. Locations in the historical findings refer to the original review.

### `Main.cpp` and `Engine.h`

- **Startup.** **R1 fixed.** `--no-console` skips console allocation. An existing console no longer triggers rebinding or repeated error dialogs. H10 and G6 already handle failures and quit status. The hidden launch checks exercise success and failure with redirected diagnostics.
- **Input.** G6 and G7 share elapsed-time transitions, route Win32 keyboard events and DirectInput pointer events separately, and respect ImGui capture. Covered by `window_and_input` and `camera_picking`.
- **Camera.** G7 bounds zoom before refreshing the view and projection, including the final floating-point step. The stale flag is gone. See `camera_picking`.
- **Geometry batches.** **R2 fixed.** Both colors and points use the same strip expansion. Reject unsupported blend modes and incomplete pairs or color sets before culling. Only visible segments enter the batch. `draw_batch_limits` covers short strips, endpoint expansion and invalid inputs.
- **Resource cost.** **R3 fixed.** The largest queue measured in one 1280 × 720 WARP startup frame contained 16 vertices. This is a baseline, not a gameplay maximum. A reusable 4,096-quad buffer leaves room for effects while reducing the two buffers from 216 MiB to 864 KiB. `draw_batch_limits` verifies a 4,097-quad submission across two uploads. Smoke mode logs the first-frame peak.
- **Lighting.** **R4 fixed.** G3 initialized unused light fields, skipped disabled lights and synchronized moving effects. Invalid or nonfinite falloff now clears the culling radius. `effect_lighting` checks each case.
- **Overlapping responsibilities.** **R5 fixed.** Both sprite types share culling, frame selection, UVs and submission while retaining their own transform caches. `sprite_precision` checks all rotated corners at 10¹⁶ world units. `scene_snapshot` covers animation and movement.
- **Dead paths.** B1 removed deferred text, FW1 and the unused conversions. B2 handles UTF-8 paths. H10 removed the truncated instance diagnostic.

### `Classes.h` and `ECS.h`

- **Entity lifetime.** **R6 fixed.** `Entity::set_system` updates the drawable and component indexes together. Detaching tolerates missing or duplicate membership. `system_membership` covers inconsistent lists and repeated removal, and `local_combat` exercises a jump.
- **Order state.** **R7 fixed.** Each payload defines its kind. Orders accept only a payload and derive the type used by the UI. Small visitors replace four dispatch classes. `order_kinds` checks the constructor, payload changes and unknown-state fallback.
- **Cancellation.** **R8 fixed.** The command queue is private with a read-only view. Handlers receive the executing order directly and `poll` makes the possibility of further planning explicit. `cancel_active_leaf` cancels a nested plan twice, then runs a new command. Construction cancellation remains covered by `construction_lifecycle`.
- **Templates.** **R9 fixed.** The template supplies the optional icon and caches collision coordinates normalized against its own source dimensions. `construction_template` checks 2,500 maximum HP, 20 starting charge, crew, a custom icon and a 60 × 40 outline. New builds still start with one HP of work, as specified by G5.
- **Weapons.** **R10 fixed.** Both creation paths use the grid balance. Cannon and missile reloads take 30 ticks and deal 10 damage per hit. The beam reloads in 480 ticks and deals 1 per hit tick. `local_combat` and `construction_lifecycle` verify damage and reloads.
- **UI.** **R11 fixed.** G7 computes menu size at layout. User names and generated text are rendered literally. Each order has a stable tree ID. `order_labels` renders percent signs, identical commands and a changing state across ImGui frames.
- **Per-tick work.** **R12 fixed.** Only active thrust emits exhaust and its light. Each system holds up to 12,000 particles. Effects, particles and ordnance advance before read-only expiry checks. Debug outlines read the original polygon. `exhaust_budget` covers 100 idle ships, saturation and expiry. `zoom_independent_combat` still checks different cosmetic loads.

### `Functions.h`

- **Routing.** H8 implements breadth-first search. A successful path excludes the origin and includes the destination.
- **Conditional route failure.** H8 returns an empty route for identical valid endpoints and no route for broken or disconnected links. `movement_failures` covers both and exercises stale node links.
- **Fleet command.** **R13 fixed.** The A shortcut checks for a system and traverses adjacent ship pairs without unsigned subtraction. `fleet_command` covers zero, one and two ships, then an emptied home system.
- **Spawning.** **R14 fixed.** Grid and constructed ships share one factory and one cached polygon. The atlas has opaque hull pixels on rows 0 and 421, confirming a 556 × 422 source with no Y shift. World size stays 556 × 442. Only grid cell (5, 5) starts with an inhibitor. `ship_parity` compares hitboxes, hulls, drives, weapons and field activation.
- **Generation.** **R15 fixed.** One pass finds the two nearest systems. After 256 rejected samples the region expands with a guaranteed reachable placement. Unique naming checks each combination at most once and reports exhaustion. `system_generation` covers the blocked five-system example, finite names and shortest multi-hop routes. The `magnitudes` JSON key stays compatible.
- **UI and debug paths.** **R16 fixed.** F1 toggles the opt-in ImGui demo and closing it persists. E and R share one nearest-system effect handler. Removed redundant beam color writes while preserving the drawn width. Menu and mouse commands already pass through `issue_move` and `issue_attack`. `debug_shortcuts` exercises all three keys.
- **Feature status.** **R17 fixed.** A colonization payload fails immediately and leaves later commands intact. The UI offers no colonization command. `unsupported_order` also verifies the attack label keeps a safe target ID after deletion.

### `Vector2.h`, `Matrix.h`, `Rect.h` and `Utilities.h`

The following probes distinguish dormant API problems from failures in the current game build.

| Location | Original behavior or risk | Resolution |
| --- | --- | --- |
| `Vector2.h:10–16,48–74,382–392` | Local default coordinates can be indeterminate. Normalizing or resizing zero divides by zero. A zero projection axis consumes random numbers. | **R18 fixed.** Coordinates default to zero. A zero direction stays zero when scaled or projected. Fractional operations require floating-point components. `vector_defaults` covers these contracts and explicit degree rotation. |
| `Vector2.h:342–366` | Both the documented unsigned and signed angle helpers returned −90° from `(1,0)` to `(0,-1)`. | **R19 fixed.** One signed implementation defines positive rotation from +X toward +Y. Magnitude is always nonnegative. `vector_angles` covers both directions, opposite vectors and zero. |
| `Vector2.h:394–441,488–515,731–746` | A zero-length segment at the origin reported a hit on a circle at `(3,4)` of radius 1. Its distance to the center was NaN instead of 5. | **R20 fixed.** Lines and segments share a guarded projection. Coincident endpoints represent a point. Clipped endpoints follow travel order. `segment_geometry` covers the reported miss, distance 5, tangency and reversed travel. |
| `Vector2.h:688–695` | Scaling a direction drawn from a square biases angles toward diagonals. A uniform radius puts more points per unit area near the center. | **R21 fixed.** System contents use a uniform angle and uniform squared radius. `annulus_sampling` checks the inner exclusion and counts 10,000 seeded points across equal areas and equal angular sectors. |
| `Matrix.h:9–45,168–171,208–211,234–242` | With identity `I`, the first diagonal entries of `2 - I` and `2 / I` were −1 and 0.5. Both overloads reverse the operands. Inverting scale `(0,1)` yielded infinity. | **R22 fixed.** Defaults are zero. Named factories replace integer flags. Scalar-left subtraction and element-wise division preserve operand order. Zero divisors and singular inverses throw, and sprites defer inversion until needed. `matrix_arithmetic` checks these cases and transform round trips. |
| `Rect.h:25–40,127–143` | Instantiating `DoubleRect::get_intersection_with_rect` produced C2440. There is no constructor accepting four scalar arguments. | **R23 fixed.** Construct the overlap from a point and a size vector. `rectangle_intersection` instantiates the public method for disjoint, touching and overlapping rectangles in either order. |
| `Rect.h:77–115,147–220` | `{{10,10},{-10,-10}}` contained `(3,4)` but missed the segment `(-2,4) → (12,4)`. Only some methods normalize bounds. | **R24 fixed.** All tests share normalized bounds. Picking is half-open, rectangle overlap requires positive area, and line clipping accepts boundary contact. `rectangle_bounds` covers reversed extents, vertical segments, points and near misses. |
| `Utilities.h:78–98,214–236` | The moving average divides by the sample count when empty. The custom assertion helpers log and continue even when the message says “Aborting”. | **R25 fixed.** Removed both unused macros that printed an error and continued. `average_timer` checks the empty, populated and capped sampling windows introduced in B1. |
| `Matrix.h:9`, `Vector2.h:34,743`, `Engine.h:1380–1383` | Standalone matrix compilation failed with C2079. Instantiating vector string conversion or standalone segment distance exposed unqualified `to_string` or `clamp` (C3861). `choose(vector<int>)` failed deduction with C2672. | **R26 fixed.** Each math header compiles first in its own translation unit. The suite links all four and runs standalone or with the game. It instantiates vector text, segment distance and integer `choose` on empty and single-element ranges. Headers include their own dependencies and shared definitions are inline. |

### `VertexShader.hlsl` and `PixelShader.hlsl`

- **Verified layout.** **R27 fixed.** Both shader stages use `ShaderInterface.hlsli` and share limits with C++. Static assertions check vertex and light sizes, field offsets and the D3D buffer limit. `shader_layout` reflects the compiled shader and compares the 49,168-byte buffer and 49,152-byte count offset with C++.
- **Numerical edge cases.** **R28 fixed.** Tube distance uses a dot product and coincident endpoints act as a point. Light attenuation has a one-meter core. Spotlight alignment is clamped and the center uses full intensity. `pixel_lighting` reads back floating-point WARP output from all three shader branches and both sides of a spotlight.
- **Maintenance and cost.** **R29 fixed.** A shader-model-5 unrolled loop uses the shared texture count. Invalid IDs show magenta. The debug overlay counts lights beyond the cap. `pixel_lighting` checks the final slot, invalid IDs and a 64 × 64 WARP draw. Before the mapping change, three draws averaged 199 µs with one light and 26,084 µs with 1,024, including upload and readback. This is a software baseline. `light_budget` checks the cap.

### Project files, settings and documentation

| Files | Review notes |
| --- | --- |
| `DirectX_Game.sln`, `DirectX_Game.vcxproj` | B1 removed the old performance sessions, sibling projects and repeated settings. The common build uses the default x64 instruction set and buffer checks. B2 stages assets with the native Visual C++ copy items. |
| `DirectX_Game.vcxproj.filters`, `DirectX_Game.vcxproj.user`, `DirectX_Game.vcxproj.vspscc`, `DirectX_Game.vssscc` | The filters now list the dependencies, test harness and runtime files. **R30 fixed.** Git now ignores per-user project settings and the obsolete Team Foundation binding files. The solution and project have no remaining source-control binding references. |
| `settings.json`, `stars.json` | **R31 fixed.** Windowed mode fits the requested size and frame to the primary work area. The README documents units and limits. `desktop_bounds` covers a small screen, a fitting request, and the UTF-8 name Boötis. |
| `README.md` | **R32 fixed.** The README now distinguishes supported orders from colonization, identifies the C++ ship and weapon definitions, and lists normal controls separately from test shortcuts. Verified against the input handlers and window procedure. |
| `LICENSE`, `arial.ttf` | **R33 fixed.** Arial is no longer tracked or copied. The game looks for the Windows installation and falls back to the font embedded in Dear ImGui. `ui_font_fallback` builds an atlas with no font file and checks the glyph needed by Boötis. |

## Comments

**R34 fixed.** Comments now describe lifetime, cancellation, tick order, jump progress, collision coordinates, construction completion and the opaque background. Removed the obsolete cursor sprite and its mandatory `marker2` atlas entry. ImGui already draws the cursor. The hidden launch, picking, lifetime and shader layout checks cover the affected paths.

Original recommendations follow.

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

## Naming

**R35 fixed.** Conversion factors, camera targets and frame layout now state their units or purpose. `EntityHandle` resolves through `live_entities_by_id`. `ShipBuilder` owns a `build_target` handle. `WeaponId` and `mount_offset_local` are shared across turret definitions and runtime state. Drawing now distinguishes `update_visual_state` and `enqueue_sprite`. Previous fixes introduced the other names below, using `poll` consistently across all order types. Tests use the renamed APIs and JSON keys are unchanged.

| Original name and location | Suggested name | Reason |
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

1. **R36 fixed.** Selection reads batches by const reference and `selection_batches` checks duplicates and deselection. The collider takes ownership of its polygon argument without an extra copy. Template definitions and read-only polygons use const references. The individual fixes above cover the original correctness findings.

   **Original recommendations.** Initialize references and light fields, fix range and timing arguments, guard empty collections, reserve the index count correctly, remove the unused polygon, and fix dormant template errors. Use `const auto&` for templates, turret definitions and polygons that are only read. Accept selection batches by const reference or span (`Classes.h:42–58`).
2. **R37 fixed.** Ships, planets, stars and both ends of a jump lane now join their system through `Entity::set_system` after construction. `generated_membership` verifies both sets of indexes and duplicate lane suppression. R5, R14, R16, G6 and G7 cover the shared creation, submission and command paths.

   **R38 fixed.** Generation, debug effects, movement and construction share one nearest-system query. `system_search` checks unequal radii, inclusive boundaries and rejection before allocation. A build resolves its destination system once.

   **Original recommendations.** Share ship creation, system membership updates, command validation, closest-system search, key transitions and sprite submission. Give each operation a single place to enforce its invariants.
3. **R39 fixed.** Navigation now builds independently of DirectX, ImGui and the ECS. `route_planning` exercises cycles and shortest paths. `jump_planning` checks safety margins, range and progress at large coordinates. Both run in the standalone suite and the regression executable.

   **R40 fixed.** `Engine.cpp` owns shared runtime storage and the window and input implementation. `Renderer.cpp` owns rendering code. Both include `Engine.h` first and link alongside the game or regression harness. The shader, timing, input and hidden launch checks exercise those boundaries.

   **R41 fixed.** `ECS.h` has an include guard. Each colony, template registry, selection and live entity index has a single definition. Separate source files compile the public headers first and exercise the shared state through the existing lifetime, construction, travel, combat and selection regressions.

   **R42 fixed.** `Functions.h` now declares the gameplay entry points. Implementation lives in `Orders.cpp`, `Weapons.cpp`, `World.cpp`, `Game.cpp` and `Input.cpp`. `shared_headers` includes the headers repeatedly in a second test source and verifies that the camera, selection, system and colony refer to the same objects as in the main harness.

   **Original recommendations.** At the time of review, `Main.cpp` included `Functions.h → ECS.h → Classes.h → Engine.h → Rect.h → Matrix.h → Vector2.h → Utilities.h`. `ECS.h` lacked an include guard. Many headers defined non-inline free functions, globals and static data members. A second game translation unit could produce multiple definitions even with include guards. Move implementation and storage to small source files, keep templates in headers, and use direct includes. Start with math and order planning so tests can run without DirectX or ImGui.
4. **R43 fixed.** `simulate_tick` finishes all damage and construction updates before private removal of destroyed ships. Only surviving entities reach `enqueue_scene`. `destruction_phase` checks consecutive casualties, handles and selection. G1 through G3 separated frame submission, camera-relative rendering and gameplay randomness. R3 and R29 record buffer and lighting measurements.

   **Original recommendations.** Introduce explicit tick, destruction and draw phases with separate random streams. Keep camera-relative conversion in the renderer. Measure before replacing containers or rewriting the ECS.

## Regression plan

| Test group | Acceptance criteria |
| --- | --- |
| Clean build and launch | A documented clean build stages assets. All supported configurations load their shaders. Missing or malformed data produces one useful diagnostic and a clean exit. |
| Entity lifetime | Destroy the shooter, target, builder and partial hull separately. Reuse an entity slot. No stale beam, job, queued marker or menu touches erased storage. A zero-hull ship takes no action. |
| Construction and travel | Compare spawned and built attributes. Test 1,000 m, maximum range, 0.2 AU, an off-system site, a disabled drive and an invalid move followed by a valid one. Queue size stays bounded. |
| Inhibition and routing | Cover the 5,050 m and 6,150 m starts, self-fields, overlapping and disabled fields, identical endpoints, no path and multiple hops. Every move progresses, waits for an explicit condition or terminates with a reason. |
| Combat and timing | Repeat a seeded fight at both zoom levels and several render rates. Aim, damage and positions match at the same tick. A jump ends system-local targeting. |
| Math, rendering and UI | Compile each public header and instantiate the reviewed templates. Test zero lengths, signed angles, negative rectangles, first-frame animation, 33 regions and a batch boundary. Verify picking during zoom, resizing, focus loss and all exit paths. |

**R44 fixed.** `seeded_fleet_combat` covers the longer seeded combat trial with two weapon cycles and different exhaust loads. The table above records the acceptance criteria. The fixed-size window prevents unsupported resizing. Message-only and synthetic input tests cover focus, pause, picking and exit behavior.

**R45 fixed.** The optional `-Hardware` regression run passed in x64 Debug, Profile and Release. Each configuration created the Direct3D 11 hardware device, initialized the DirectInput mouse and keyboard and called `Present` on a hidden window with the actual assets. The standard WARP launch and negative cases still run. To include this probe, run `.\tests\run.ps1 -Configuration Debug,Profile,Release -Hardware`.

**Manual checks remaining.** Exercise physical mouse and keyboard capture, focus switching, and visible windowed and fullscreen presentation. Neither hidden launch acquires the input devices.
