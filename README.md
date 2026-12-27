<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/imgs/breach_lockup_dark.png">
    <source media="(prefers-color-scheme: light)" srcset="docs/imgs/breach_lockup_light.png">
    <img alt="Breach" src="docs/imgs/breach_lockup_dark.png" width="600">
  </picture>
</h1>

<p align="center">
  <a href="#licensing"><img src="https://img.shields.io/badge/License-GPLv3%20%2B%20game%20exception-orange.svg" alt="License: GPLv3 + game exception"></a>
  <a href="https://github.com/inanevin/breach/issues"><img src="https://img.shields.io/github/issues/inanevin/breach.svg" alt="Open GitHub issues"></a>
  <img src="https://img.shields.io/github/repo-size/inanevin/breach.svg" alt="GitHub repository size">
</p>

Breach is a hand-crafted 3D game engine that works in the unique combination between a framework and an engine with a toolset. It is aimed for highly performant 3D desktop games, although its architecture allows for customizing it for any use.

[Features](#fun-part-features) · [Building](#building--minimum-requirements) · [Contributing](CONTRIBUTING.md) · [Report a bug](https://github.com/inanevin/breach/issues/new?template=bug_report.yml) · [Licensing](#licensing)

![Sunlight falling across a toy shop in the Breach editor viewport](docs/imgs/toy_scene.png)

## Why is it made?

Breach is the final form of my personal custom engine work (so far). Starting with [Lina Engine](https://github.com/inanevin/LinaEngine), further continuing with [Stakeforge](https://github.com/inanevin/stakeforge), I’ve been developing open-source engines and frameworks for personal development purposes since 2019. As I kept getting better, and also started working in the industry as an engine programmer, I’ve pushed forward into making one proper engine, fixing my mistakes and completing my future-set from previous works.

## Why would you use?

Any of the simple reasons:

- You don’t want a bloated codebase.
- You want a targeted codebase, aiming for 3D desktop games, with predictable/deterministic memory usage and performance.
- In the means of performance, you want to pay only for what you use.
- You want the benefits of an engine toolset, proper 3D editor and asset support, production ready renderer, engine components, viewport toolset etc. while still having the freedom of customization.

If you use AI in your development, either partially or fully without caring about any of the above points, Breach also provides you with; majorly text based asset formats, clean & modular architecture, [MCP tool for editor](breach_mcp) as well as [well-defined ruleset for agents](assets/packaging/templates/project/AGENTS.md) to work with Breach.

## AI Usage

Breach comes from my codebase I’ve created for [Lina Engine](https://github.com/inanevin/LinaEngine), later evolved to [Stakeforge](https://github.com/inanevin/stakeforge), in around 2019. The core of the engine, architecture, bulk of the code and runtime is fully hand-crafted. AI usage was introduced very slowly around mid 2026, being limited to being a glorified refactor engine. Later on, I’ve started using LLMs more for editor widgets and overall verbose editor code, as majority of it is extremely repetitive, copy-paste and redundant widget code. AI was not used to make architectural decisions, designs or in any means of vibe coding. 

## Features and Technicalities

### Core, runtime and editor

Breach is structured in clear boundaries. You can use [breach_core](breach_core) as a dynamic library and write your own game on top.

- Core includes platform, filesystem, io, serialization and memory utilities, along with custom data structures and pool, frame, chunk allocators. Moreover, there are helpers for hashing, packing, input, reflection and serialization.
- If you want a bit more, core also offers runtime structures like world, physics, stock rendering, resource management, animation, particles, audio and many more features.
- The [editor](breach_editor) is built with a completely custom vector graphics and widget backend, which is the shared backend with gameplay UI. It works on top of core, with core having no tooling dependencies. Similarly, a [game host](breach_game) is built on top of the core, which is what runs when you package your game.

![Breach editor with the world viewport, sequencer, animation preview and asset browser open side by side](docs/imgs/editor.png)

Regardless of whether you are picking parts or using Breach as a whole, here is some of the important feature sets:
### Game plugins and customization

- **[C++ game plugins](assets/packaging/templates/plugin):** Breach allows you to manage a c++ plugin per project that you can use to write gameplay, register components that are auto-exposed to reflection systems as well as write custom dockable editor panels.
- **[Custom renderer](breach_core/src/brc/core/runtime/world_renderer/world_renderer.hpp):** Breach asks your game plugin to give a renderer instance, which by default is the stock PBR renderer, which you can extend/modify. Or if you prefer, you can write a completely custom renderer. Breach asks you to implement certain functionalities for editor compatibility, like editor selection outlines or viewport debug modes, which are up to you to fulfill.
- **[Custom assets](breach_editor/src/brc/editor/assets/editor_asset_descriptions.hpp):** Similarly, even though the Breach asset system provides shaders, materials, data tables, meshes, collisions, animations, skeletons, ragdolls and more, you can also register custom asset descriptors for parsing your own data for your project.

### Stock Features

#### Simulation, memory and profiling

- Breach is multi-threaded by default, where main thread handles UI, input and simulation, and render thread is separate, communicating through snapshots via triple-buffered mailbox pattern.
- Gameplay simulation world is based on an ultra-fast bitset [ECS](breach_core/src/brc/core/runtime/world/ecs.hpp) world via POD component types. ECS allows queries and inner-joins with optional or excluded tables. Worlds include hierarchies, tags, prefabs, cameras, audio sources, particles, sprites, decals, line renderers and more. Physics is handled by [Jolt](https://github.com/jrouwe/JoltPhysics), with components exposed for constraints, character movers and ragdolls.
- Majority of the allocations by these sub-systems are fixed allocations, meaning they do not grow and are predictable across the lifetime of your game. Breach asks the game plugin to supply the memory limits, so you can set pool capacities and memory page sizes for your game.
- Breach includes [Tracy](https://github.com/wolfpld/tracy) profiling brackets, you can profile both the engine core as well as your game easily.

#### Rendering

[Stock renderer](breach_core/src/brc/core/runtime/stock_world_renderer) includes:

- Physically based materials, bindless resources using Shader Model 6.6 descriptor heap indexing, depth prepass, deferred and forward passes, clustered lighting, skinned meshes, sprites, debug drawing, particles.
- Directional, point, spot and rectangular area lights with dynamic shadows, cascaded directional shadows, light cookies and reflection probes with filtered specular maps and diffuse spherical harmonics.
- [AMD Fidelity FX](breach_core/deps/fidelityfx-1.1.4) integration, including Brixelizer Global Illumination and LPM Tonemapper.
- HBAO+ based screen-space ambient occlusion, fog, gradient and cubemap skies, physically correct bloom, automatic exposure, tone mapping, color grading and 1x SMAA.

#### Assets and cooking

Breach Editor supports variety of assets, which are raw resources you edit that gets cooked into binary format for runtime [resource manager](breach_core/src/brc/core/runtime/resources/resource_manager.hpp) to load. This includes:

- Importing GLTF scenes, meshes, skeletons, materials, animations and textures, with mesh compression and block compressed texture options.
- Import HDR cubemaps, create shaders, materials, fonts, audio, curves, data tables, prefabs, widgets and sequences.

#### Animation and physics

- Breach has layered animation state machines with cross-fades, 1D and 2D blend spaces, joint masks, animation events and slot attachments. Gameplay or physics can use blend poses and override individual bones.
- Jolt allows rigid bodies, collision layers, physical materials, raycasts, characters, ragdolls and constraints.

![Animation editor previewing a character mid-kick above the keyframe timeline](docs/imgs/animation_editor.png)

<p align="center">
  <a href="docs/imgs/skeleton_editor.png"><img src="docs/imgs/skeleton_editor.png" width="49%" alt="Skeleton editor showing a character in a T-pose with the joint hierarchy selected"></a>
  <a href="docs/imgs/ragdoll_editor.png"><img src="docs/imgs/ragdoll_editor.png" width="49%" alt="Ragdoll editor showing a simulated character on the floor with collision shapes overlaid"></a>
</p>

### Editor utilities

- **World editor** — Breach allows you to block out your level, drag and drop assets into the viewport, edit multiple entities at once, create prefabs, undo/redo your changes etc.
- **Asset previewers** — You can preview meshes, textures, animations and audio directly in the editor. The skeleton viewer also allows you to edit joint masks and attachment slots. Similarly, you can edit and simulate your ragdolls in the ragdoll viewer.
- **Materials and particles** — There are utilities for packing multiple textures into the channels of a single texture, creating materials using your own shaders and editing particle emitters.
- **[Sequencer](breach_editor/src/brc/editor/ui/widgets/sequencer)** — You can bind entities in your world to a sequence, keyframe component properties, add animation and audio clips, camera cuts and events. You can scrub through the timeline and preview the whole thing in the viewport.
- **[Widget editor](breach_editor/src/brc/editor/ui/panels/widget_editor)** — You can create the UI for your game, arrange widgets in a hierarchy, edit their layout and preview your changes as you go.
- **C++ game plugins** — You can compile and reload your game plugin from the editor, including your own [dockable editor panels](assets/packaging/templates/plugin/editor).
- **[MCP tool](breach_mcp)** — If you use AI in your development, Breach allows your agent to work directly in the running editor. It can create entities, edit components, place prefabs, block out levels, edit assets, widgets and sequences etc.

<p align="center">
  <a href="docs/imgs/blockout.png"><img src="docs/imgs/blockout.png" width="49%" alt="Level blockout tools with stairs, an arch and a custom brush in the viewport"></a>
  <a href="docs/imgs/sequencer.png"><img src="docs/imgs/sequencer.png" width="49%" alt="Sequencer tracks and keyframes below a camera preview of an armored character"></a>
</p>

## Contributing & Future

Check [contributing guidelines](CONTRIBUTING.md) for extending Breach! All contributions and discussions in line with the guidelines are welcome.

I would like Breach to take off, and become a solid alternative in the existing market. Because I do believe, even in the middle of AI age where everyone is posting an engine, Breach is visibly and feelingly different, and fills a spot in the market: a high quality template toolset for extremely performant desktop games.

[Read the coding guidelines](docs/coding-guidelines/index.md) · [Report a bug](https://github.com/inanevin/breach/issues/new?template=bug_report.yml)

## Building & minimum requirements

### Platform and hardware

- Windows x64. The default [Jolt build](breach_core/deps/JoltPhysics-5.4.0/Build/CMakeLists.txt) enables AVX2, FMA, F16C, LZCNT and TZCNT.
- A DirectX 12 GPU and driver with Shader Model 6.6 or newer and Resource Binding Tier 3.

### Build tools

- Visual Studio with the **Desktop development with C++** workload, an MSVC toolchain with C++23 support and the Windows SDK.
- [CMake 4.0+](https://cmake.org/download/) and [Python 3.10+](https://www.python.org/downloads/windows/). CMake uses Python for build metadata and packaging.

### Build and run

Run these commands in PowerShell from the repository root with a Visual Studio generator.

```powershell
cmake -S . -B _build -A x64
cmake --build _build --config Release --target breach_editor_launcher --parallel 4
Push-Location .\_build\bin\Release
.\breach_editor_launcher.exe
Pop-Location
```

The launcher target builds the core, editor, game and MCP server, then packages the assets and plugin SDK. Run the launcher from its output directory so the editor finds `assets/assets_manifest.brc_asset` in its working directory. For a debug or profiling build, replace `Release` in the build command and directory path with `Debug` or `Profile`.

## Vendor

| Area | Projects |
| --- | --- |
| Containers and data | [Parallel Hashmap](https://github.com/greg7mdp/parallel-hashmap), [ConcurrentQueue](https://github.com/cameron314/concurrentqueue), [ReaderWriterQueue](https://github.com/cameron314/readerwriterqueue), [JSON for Modern C++](https://github.com/nlohmann/json), [LZ4](https://github.com/lz4/lz4), [umHalf](breach_core/src/brc/core/vendor/um/umHalf.h) |
| Meshes and animation | [TinyGLTF](https://github.com/syoyo/tinygltf), [meshoptimizer](https://github.com/zeux/meshoptimizer), [delaunator-cpp](https://github.com/delfrrr/delaunator-cpp) |
| Images and text | [stb](https://github.com/nothings/stb), [Compressonator](https://github.com/GPUOpen-Tools/compressonator), [FreeType](https://freetype.org/) |
| Physics and audio | [Jolt Physics](https://github.com/jrouwe/JoltPhysics), [miniaudio](https://github.com/mackron/miniaudio) |
| DirectX 12 | [DirectX Headers](https://github.com/microsoft/DirectX-Headers), [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler), [D3D12 Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator), [D3DX12 Residency](breach_core/src/brc/core/gfx/backend/dx12/sdk/Residency/d3dx12Residency.h) |
| Lighting and post-processing | [FidelityFX SDK 1.1.4](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/releases/tag/v1.1.4) ([bundled subset](breach_core/deps/fidelityfx-1.1.4)), [NVIDIA HBAO+](https://github.com/NVIDIAGameWorks/HBAOPlus), [SMAA](https://github.com/iryoku/smaa) |
| Profiling | [Tracy](https://github.com/wolfpld/tracy), [PIX](https://devblogs.microsoft.com/pix/) |
| Typefaces | [IBM Plex](https://github.com/IBM/plex), [Orbitron](https://fonts.google.com/specimen/Orbitron), [Play](https://fonts.google.com/specimen/Play) |

## Licensing

Copyright © 2026–present Inan Evin.

Breach is licensed under the [GNU General Public License, version 3](LICENSE), with the [Breach Game Linking Exception, version 1.0](GAME-LINKING-EXCEPTION.md). Breach comes without warranty.

| What you distribute | What the exception allows or requires |
| --- | --- |
| A game, including a commercial game | Your independently authored game code and assets can stay proprietary. You can ship the runtime in binary form, including your engine modifications, without releasing its source or providing relinking files. Breach credit is optional. |
| A level editor or modding tool for that game | The same permission applies when the tool is specific to that game and cannot be used to create or export independent games or applications. |
| Breach source, a standalone engine, SDK, framework or general-purpose development tool | GPLv3 applies, including its applicable source and notice requirements. Preserve the attribution specified in [section 6](GAME-LINKING-EXCEPTION.md#6-notices-and-attribution). |

The game permission covers static and dynamic linking, whether you use a prebuilt editor or build it yourself. Third-party code and assets retain their own licenses and notice requirements. See the [full exception](GAME-LINKING-EXCEPTION.md) for the definitions, scope and terms for downstream modifications.
