# Performance and memory

[All guidelines](../index.md)

## Choose storage by lifetime

| Data | Preferred storage |
| --- | --- |
| Small temporary list with a known upper bound | Fixed array or [`inplace_vector_t<T, N>`](../../../breach_core/src/brc/core/data/inplace_vector.hpp) |
| Dynamic scratch data for the current frame | [`frame_vector_t<T>`](../../../breach_core/src/brc/core/data/frame_vector.hpp) or [`frame_string_t<char>`](../../../breach_core/src/brc/core/data/frame_string.hpp) |
| Persistent collections | Contiguous storage with reserved capacity or an existing pool with typed handles |
| Borrowed data | A reference or `span_t` whose owner outlives the use |

Never construct a default heap-backed `vector_t<T>`, `string_t`, map or other allocating container as a local in a tick, update, render, draw, per-frame callback or other hot loop. Reuse storage or choose a bounded or frame-allocated container from the table. Keep frame allocations within the owning thread and frame.

## Layout and allocation

- Avoid unnecessary allocations in hot paths. Reserve storage up front when expected counts are known or can be estimated.
- When reusing an existing vector, prefer `resize(0)` instead of `clear()`.
- Prefer contiguous storage, pool allocators, handles, indices, and compact POD-like metadata where appropriate.
- Use the project memory macros from [memory.hpp](../../../breach_core/src/brc/core/memory/memory.hpp) for raw memory operations: `BRC_MEMCPY`, `BRC_MEMMOVE`, `BRC_MEMSET`, and `BRC_MEMCMP`. Do not use `std::memcpy`, `std::memmove`, `std::memset`, or `std::memcmp` in engine/editor code.
- Preserve cache-friendly iteration. Be cautious with pointer-heavy structures, heap allocation per object, virtual dispatch in hot paths, and scattered ownership.
- Check object sizes, alignment and padding, especially for renderer, world, ECS-like, allocator, command, and descriptor code.
- Do not add hidden copies of large objects, vectors, strings, GPU descriptors, command data, or resource descriptions. Prefer references, spans, handles, indices, and move semantics where appropriate.
- Be deliberate with construction, destruction, and reallocation. Non-trivial types need explicit lifetime handling when raw storage or custom allocators are involved.
- Prefer compile-time checks and type safety when they have no runtime cost, for example strongly typed handles and tag types.
