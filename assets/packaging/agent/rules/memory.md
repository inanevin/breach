# Containers, allocation and lifetime

[Project guidelines](../index.md)

Choose storage by lifetime. Include the matching header under `brc/core/data/`, for example `<brc/core/data/frame_vector.hpp>`. Use the Breach aliases in game interfaces and implementations in place of spelling out `std::vector`, `std::string`, `std::unordered_map` or custom buffers.

| Lifetime or constraint | Preferred storage |
| --- | --- |
| Borrowed data | `brc::span_t<const T>` for read-only ranges, `brc::span_t<T>` for writable ranges and `brc::string_view_t` for borrowed text. Breach spans have `.data` and `.size` fields. |
| Small bounded scratch | A fixed array for a fixed count or `brc::inplace_vector_t<T, N>` for a varying count with a proven upper bound. Account for stack size. |
| Dynamic frame scratch | `brc::frame_vector_t<T>`, `brc::frame_string_t<char>` and `brc::frame_hash_map_t<K, V>` on a thread with an active frame arena. |
| Long-lived game state | `brc::vector_t<T>`, `brc::string_t` and `brc::hash_map_t<K, V>` owned by the appropriate game system. Reserve capacity where known. |
| Fixed capacity chosen at runtime | `brc::fixed_vector_t<T>` allocates on the heap at `init`. Initialize it once and reuse it. |
| Reflected component data | Plain fields, fixed character buffers and supported inline arrays from [the reflection guide](../guides/cpp_plugin.md). Keep dynamic ownership, borrowed pointers and scratch storage outside components. |

## Frame and simulation code

Never construct default heap-backed containers in ticks, per-frame updates, draw calls, UI callbacks or hot loops. Iterate ECS rows directly when possible. For a changing set of results, reuse reserved storage with `resize(0)` or use frame scratch. Reserve once outside the inner loop. Frame allocations accumulate until the arena resets, even across multiple fixed steps in a frame.

```cpp
brc::frame_vector_t<brc::entity_id_t> targets = {};
targets.reserve(candidates.size);

for (const brc::entity_id_t entity : candidates)
{
    if (world.is_alive(entity))
        targets.push_back(entity);
}
```

Here `candidates` is a `brc::span_t<const brc::entity_id_t>` from the current world. Consume `targets` on this thread before the frame ends. Never retain frame storage in a callback, async job, render snapshot or later frame. The engine owns arena initialization and reset. Use persistent storage on threads without an engine frame arena.

## Ownership and memory

- Keep frequently traversed data compact. Pass large data by reference or view. Respect owner lifetime and invalidation on reallocation. Prefer the existing ECS, resource handles or typed pools such as `brc::gen_pool_t` in `core/memory/gen_pool.hpp` over one heap allocation per object.
- Preserve the starter CMake integration of `memory_operators.cpp`. It routes plugin allocation through Breach. Avoid custom global operators, raw `malloc` and per-object `new` in hot paths.
- For necessary raw storage use `<brc/core/memory/memory.hpp>`. Pair `BRC_MALLOC` with `BRC_FREE` and `BRC_ALIGNED_MALLOC(alignment, size)` with `BRC_ALIGNED_FREE`. Follow the supplying API's release contract for returned buffers. Construct and destroy nontrivial objects explicitly when managing raw storage.
- Use `BRC_MEMCPY`, `BRC_MEMMOVE`, `BRC_MEMSET` and `BRC_MEMCMP` only where byte operations are valid. Avoid byte-copying owners or comparing padding.
