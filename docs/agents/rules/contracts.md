# Contracts, APIs and ownership

[All guidelines](../index.md)

## Internal contracts and operational failures

Validate external input at the boundary. Inside the engine, rely on the established contract and reflection constraints. Avoid repeated normalization, sanitization, fallback logic and special-case validation helpers unless explicitly requested.

| Situation | Response |
| --- | --- |
| A caller violates an internal invariant | Use `BRC_ASSERT` where it protects a meaningful contract or improves diagnosis. Avoid silent early returns. |
| An optional object is absent, a query misses or a user-driven teardown races with a request | Handle the expected outcome through the documented result path. An expected miss needs no error log. |
| File I/O, allocation, resource creation, shader compilation, OS or graphics calls fail | Handle the result explicitly. [Report the failure](logging.md) near the call that has the most useful context. |

Assume callers of `resize_surface`, `destroy_surface` and similar internal functions supply valid IDs, pointers and handles. Use assertions for programmer errors and explicit error returns only for expected operational failures. Avoid reflexive null checks, bounds checks and assertions. If a surface owns valid UI and swapchain resources, call their teardown operations directly. Guards such as `if (surface.ui)` and `if (!surface.swapchain.is_null())` would hide lifecycle bugs. Branch on absence only if the design allows it.

## Data boundaries

- Runtime loaders may trust editor and cooker output, including headers, offsets, sizes, counts and payload layout. Avoid rechecking cooked data in the runtime. Handle genuine operational failures such as I/O, allocation and external library errors.
- Normalize paths once using [filesystem utilities](../../../breach_core/src/brc/core/io/file_system.hpp) such as `file_system_t::fix_path` or `file_system_t::fix_path_end_slash`. Trust the slash and path conventions guaranteed by project paths, scanned assets and helpers. Avoid appending slashes by hand.

## API and ownership

- Keep engine-internal APIs explicit about ownership, lifetime and the point where a reference becomes invalid. Use handles or ids for persistent references when the surrounding system does so.
- Do not make handles from different resource or pool types interchangeable. Prefer strongly typed handles or tag parameters when the distinction matters at compile time.
- For the Breach API/runtime boundary, use the canonical engine/runtime PODs, handles, and project aliases (`u32`, `u64`, etc.) directly. Do not create duplicate "C-compatible" mirror types, duplicate handles, `<stdint.h>` aliases, or extra `extern "C"` / `__cplusplus` compatibility scaffolding unless explicitly requested.
- For resource creation/destruction, follow the existing create/destroy and init/uninit patterns. Creation can return explicit error codes or null/invalid ids only when failure is a normal operational outcome.
- Do not add synchronization, atomics, locks, or thread handoff behavior without checking the existing threading model and render-thread assumptions.
- Follow the existing render snapshot handoff. Check which thread owns a value and how it reaches the next frame. Never retain a pointer into scratch memory in a published snapshot.
