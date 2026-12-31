# Breach game project guidelines

Game code builds into a C++ plugin DLL loaded by Breach Editor and the standalone runtime. Keep game code in `Source/` and treat the installed SDK and generated files as read-only. The editor refreshes this directory on SDK changes. You can create an `AGENTS.md` in the project root to point to `Intermediate/Agents/index.md` and add game-specific instructions.

## Before editing or reviewing

Read [sdk_paths.txt](sdk_paths.txt). Use `engine_include_and_sources` to look up public signatures, XML comments and examples in the installed SDK. For example, `<brc/core/math/vec3f.hpp>` maps to `core/math/vec3f.hpp` under that directory. Avoid APIs marked `[Engine Internal]`. Check the closest game implementation first.

For **every C++ change or review**, including editor extensions, read all five files in full. Follow the same conventions in new files and existing code.

1. [C++ style and headers](rules/cpp.md)
2. [Engine types, math and helper reuse](rules/engine.md)
3. [Containers, memory and allocators](rules/memory.md)
4. [Contracts, ownership and game logging](rules/contracts.md)
5. [Plugin lifecycle, ECS and reflection](guides/cpp_plugin.md)

For file I/O, paths, saves, streams, JSON or deserialization also read [I/O and serialization](rules/serialization.md). Read the relevant [topic guides](#topic-guides) before working on those systems. Revisit this list if the task expands.

With the Breach MCP server, read `breach://agent/overview` and `breach://agent/sdk_paths`. Links such as `rules/cpp.md` and `guides/cpp_plugin.md` correspond to `breach://agent/rules/cpp` and `breach://agent/guides/cpp_plugin`. When the editor is open, prefer its live tools for asset and world edits, reflection queries, plugin compile/reload, play tests, logs, captures and cooking.

## Project layout

| Path | Committed to Git? | Purpose |
| --- | --- | --- |
| `<Project>.brc_project` | Yes | Project settings, rendering/physics defaults, editor layout |
| `Source/` | Yes | Game plugin C++ sources (`CMakeLists.txt`, components, gameplay, reflection) |
| `Source/editor/` | Yes | Editor-only C++ code (panels, edit-time tools) — automatically stripped from `Packaged` builds |
| `assets/` | Yes | Project assets (`.brc_asset` descriptors, `.hlsl` shaders, imported source files) |
| `AGENTS.md` | Project choice | Project-specific agent instructions (owned by the game developer) |
| `.mcp.json` | No | Machine-local MCP server registration (`breach`) auto-updated by the editor (Claude Code / Cursor) |
| `.codex/config.toml` | No | Machine-local Codex CLI MCP server registration (`[mcp_servers.breach]`) auto-updated by the editor |
| `Intermediate/` | No | Generated VS solution, CMake/compiler logs (`generation.log`, `build.log`), MCP discovery (`editor_mcp.json`), and synced `Agents/` docs |
| `Cache/` | No | Cooked binary asset cache managed by the editor — **never edit directly** |
| `Cooked/` | No | Packaged game build output — **never edit directly** |
| `Library/` | No | Compiled game plugin DLL outputs — **never edit directly** |

---

## Engine constraints

1. **Coordinate System & Units**: Right-handed Y-up: `right = (+1, 0, 0)`, `up = (0, +1, 0)`, `forward = (0, 0, -1)`. Distances are in meters, rotations are quaternions (`brc::quat_t`), angles in API parameters are labeled (`*_degrees` vs radians).
2. **ECS Components Must Be POD**: Any component or nested struct registered with `plugin_type_schema_t` must be `std::is_trivially_copyable_v<T>` and `std::is_standard_layout_v<T>`, and must declare `BRC_DEFINE_TYPE_ID(game::my_type_t)` inside `namespace brc`.
3. **Null Sentinels**: Use `brc::NULL_ENTITY_ID`, `brc::NULL_ENTITY_GUID`, `brc::NULL_RESOURCE_HANDLE`, and `NULL_SID` (they are `static inline constexpr` inside `namespace brc`, except `NULL_SID` which is a macro).
4. **Fixed-Step vs. Per-Frame Ticks**:
   - Fixed-step order per simulation step: `tick_logic` -> physics -> `tick_post_physics` -> skeletal animation -> `tick_post_animation` -> world events -> `tick_post`.
   - Variable-rate per-frame update: `update(world)` (once per rendered frame).
   - Edit-time tick (not playing): `editor_tick(world, dt)` (editor builds only).
5. **Editor-Only Isolation**: Keep editor-only headers and `.cpp` files under `Source/editor/` and guard any editor calls in shared files with `#ifdef BRC_EDITOR`. `Packaged` builds do not define `BRC_EDITOR`, do not compile `Source/editor/*`, and do not link `Breach::editor`.
6. **Hot-Reload Hygiene**: Register editor panels, hooks, or plugin-wide state in `game::load()` and unregister/clean them up symmetrically in `game::unload()`.
7. **Logging**: Use `BRC_GAME_INFO(...)`, `BRC_GAME_WARN(...)`, `BRC_GAME_ERR(...)` (fmt-style `{0}`, `{1}` placeholders) from `<brc/core/io/log.hpp>`.
8. **Asset Safety**:
   - Do **not** invent random `.brc_asset` files for binary/imported types (`.glb` models, `.png`/`.jpg` textures, `.hdr` cubemaps, `.mp3` audio, `.ttf` fonts) without running through the editor importer.
   - Do **not** manually edit `Cache/`, `Cooked/`, `Library/`, or binary blobs (`.brc_mesh`, `.brc_anim`, `.brc_col`).
   - Do **not** break or duplicate 64-bit asset/entity GUIDs when editing JSON assets.

---

## Topic guides

- [C++ plugin](guides/cpp_plugin.md) — Plugin callbacks, `world_t` & ECS queries (`ecs_t::inner_join`), reflection registration (`plugin_type_schema_t`), and starter plugin layout.
- [Assets and formats](guides/assets_and_formats.md) — `.brc_asset` envelope, all 19 built-in asset types, world/prefab JSON contracts, UI widget JSON layout/paint schema, and default asset GUIDs.
- [Editor and workflows](guides/editor_and_workflows.md) — `Debug` vs. `Packaged` builds, Breach MCP server (`.mcp.json` / `.codex/config.toml`) & full live tool index, reading build logs, and SDK header paths.
- [Shaders and materials](guides/shaders_and_materials.md) — DXC SM 6.6 / HLSL 2021 rules, global root constants & static samplers, bindless helpers, `BRC_MATERIAL_*` macros & cbuffer packing, pass hooks (GBuffer, forward, decals, sprites, particles, lines, skybox), and `custom_shader` cooking (`cook_custom_shader`).
- [Rendering and postprocess](guides/rendering_and_postprocess.md) — `world_renderer_t` vs. `stock_world_renderer_t` pipeline, extending the stock renderer via composition, injecting pre-tonemap / post-tonemap / post-finalize post-process passes, exact render target states & view indices, and threading/GPU lifetime rules.
- [Physics and characters](guides/physics_and_characters.md) — Exact fixed-step & per-frame tick ordering, `physics_world_t` & Jolt components, `component_character_mover_t` rotation/position ownership rules, kinematic moving platforms, sensor & query filter traps, constraints, vehicles, ragdolls, and collider scaling rules.
- [Animation and audio](guides/animation_and_audio.md) — `animation_processor_t` state machines, layers, 1D/2D blend spaces, notifies, bone sockets, `in_place` motion & ragdoll takeover; `audio_engine_t` & `world_audio_controller_t`, buses, resident vs. streamed audio, 3D listeners, and `time_scale`/pause rules.
- [Sequencer](guides/sequencer.md) — World Sequencer asset & binding model, all 9 track kinds (transforms, spline paths, look-at, animation clips, reflected properties, audio/particle triggers), camera cuts & blends, typed custom events, runtime C++ callbacks, and end-to-end MCP authoring + preview workflows.
- [Editor extensions and assets](guides/editor_extensions_and_assets.md) — Custom dockable editor panels (`editor_panel_t`), reusable editor widgets, draw-order batching, custom asset types & importers (`cook_fn`, 256×144 thumbnails), undo/redo commands, and mandatory hot-reload cleanup.
- [Gameplay systems](guides/gameplay_systems.md) — UI Canvas runtime (`world_canvas_controller_t`), Sequencer runtime (`world_sequence_controller_t`), Particles (`world_particle_simulation_t`), event-driven Input & `world_screen_t`, and deferred `world_t::load_level`.

## Before finishing

Check every modified function for stack-local initialization, spacing, lifetime and hot-loop allocations. Review new helpers and dependencies against the SDK. Follow the [build and verification checklist](guides/editor_and_workflows.md), exercise the changed behavior and report what you tested.
