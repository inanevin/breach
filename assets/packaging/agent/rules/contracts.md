# Contracts, ownership and game logging

[Project guidelines](../index.md)

## Lifetimes

- Follow `Source/game_plugin.cpp` and the [plugin lifecycle](../guides/cpp_plugin.md). Register callbacks through `game::register_callbacks`. Keep the SDK entry point and ABI checks intact. Use the SDK's own PODs and handles across the DLL boundary.
- Match the owner to the lifetime. Release per-play state at `end_play`. Undo plugin-wide registrations and release plugin state at `unload`. Pair `init` with `uninit` and `create` with `destroy`. Ensure no callbacks, jobs, panel factories or pointers into the DLL survive unload. Supply matching destruction callbacks where the API requires them.
- Use `brc::NULL_ENTITY_ID`, `brc::NULL_ENTITY_GUID`, `brc::NULL_RESOURCE_HANDLE` and `NULL_SID`. Runtime entity slots can be reused. Resolve durable GUID references in the current world. Avoid retaining component pointers across structural changes, world teardown or reload.
- Keep reflected component fields trivially copyable and standard layout. Follow the [reflection registration examples](../guides/cpp_plugin.md). Avoid parallel object graphs duplicating ECS state. Keep mutable simulation in its appropriate fixed-step callback and presentation in the frame update.
- Respect thread affinity. Use the [render handoff](../guides/rendering_and_postprocess.md) for render data. Never publish references into frame scratch or mutate the live world from a render callback.

## Failure handling

Validate game input, files and imported data at their boundaries. Trust established invariants inside the game. Use `BRC_ASSERT` from `<brc/core/io/assert.hpp>` for meaningful programmer errors. Keep side effects outside assertions. Avoid silent early returns that hide broken state.

Use `find_as_const<T>` or `find_as<T>` when a component may be absent and `get_as_const<T>` or `get_as<T>` for required components. An expected miss needs no error log. Check file operations, asset acquisition and other fallible calls explicitly.

Use `<brc/core/io/log.hpp>` and the game log channel. Select `BRC_GAME_TRACE`, `BRC_GAME_INFO`, `BRC_GAME_WARN` or `BRC_GAME_ERR`. Include the failing path or identifier and reason where available. Use indexed format arguments such as `BRC_GAME_ERR("failed to save {0}", path)`. Avoid console printing, engine-channel macros, redundant function names and repeated logs in per-frame loops.
