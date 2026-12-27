# Memory, contracts and errors

[All guidelines](index.md) · [C++ style and headers](cpp.md)

## Choose storage by lifetime

| Data | Preferred storage |
| --- | --- |
| Small, bounded temporary list | A fixed array or [inplace_vector_t](../../breach_core/src/brc/core/data/inplace_vector.hpp) with a known upper bound |
| Dynamic scratch data for the current frame | [frame_vector_t](../../breach_core/src/brc/core/data/frame_vector.hpp) or [frame_string_t](../../breach_core/src/brc/core/data/frame_string.hpp) |
| Persistent collections | Contiguous storage with reserved capacity or an existing pool with typed handles |
| Borrowed data | A reference or `span_t` whose owner outlives the use |

- Never construct a default heap-backed vector, string or map in a tick, draw, update or other hot loop. Reuse storage and prefer `resize(0)` when resetting a vector. Keep frame allocations within the owning thread and frame.
- Keep frequently traversed data compact. Order fields by decreasing alignment and size where ownership, initialization and layout constraints allow. Check padding before adding fields to high-count components or render commands.
- Avoid hidden copies of strings, descriptors, resource data and command buffers. Account for construction and destruction in raw storage. For raw memory operations use `BRC_MEMCPY`, `BRC_MEMMOVE`, `BRC_MEMSET` and `BRC_MEMCMP` from [memory.hpp](../../breach_core/src/brc/core/memory/memory.hpp).
- Check which thread owns a value and how it reaches the next frame before changing synchronization. Follow the existing render snapshot handoff. Never retain a pointer into scratch memory in a published snapshot.

## Ownership and contracts

Pair `init` with `uninit` and `create` with `destroy`. Make the owner and the invalidation point clear. Use the engine's own handles and POD types across plugin boundaries. Keep handles for different pools distinct and avoid mirror structures.

Validate external data when it enters the system. The runtime can rely on the layout, offsets and counts written by the cooker. Normalize paths once using the existing filesystem utilities. Avoid repeating these checks in inner loops.

| Situation | Response |
| --- | --- |
| A caller violates an internal invariant | Use `BRC_ASSERT` where it helps diagnose the bug. Avoid silent early returns. |
| An optional object is absent or a query misses | Follow the documented result path. An expected miss needs no error log. |
| A file, allocator, shader compiler, OS or graphics call fails | Handle the result explicitly. Report the failure near the call that has the most useful context. |

Use `BRC_ERR`, `BRC_WARN`, `BRC_INFO` and `BRC_TRACE` at the appropriate level. Include the relevant path, resource or error details. The logger supplies the namespace and function name.

## Reuse helpers

Search [data utilities](../../breach_core/src/brc/core/data), [math](../../breach_core/src/brc/core/math) and [I/O](../../breach_core/src/brc/core/io) before adding a helper. Put reusable logic in its owning module and mention the addition in your change summary. Reserve anonymous namespaces for genuinely file-local work.

Use `std::find` or `std::find_if` directly for a simple lookup. Inline trivial one-off comparisons and context lookups. A validity check that belongs to a descriptor can live on that descriptor.
