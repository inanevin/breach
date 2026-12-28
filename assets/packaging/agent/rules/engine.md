# Engine types, math and helper reuse

[Project guidelines](../index.md)

Before adding a type or utility, search `Source/` and the installed SDK at `engine_include_and_sources` from [sdk_paths.txt](../sdk_paths.txt). Inspect the header and a call site. Paths below are relative to that directory. Include them as `<brc/core/...>`.

Use Breach's public types even when they alias standard types. Match callback signatures exactly. Use standard language facilities, type traits and algorithms such as `std::find_if`, `std::clamp` and `std::move` directly where appropriate. If the SDK lacks a suitable primitive, keep the alternative local to the game feature and explain the choice. Avoid wrapping simple lookups or copying engine code into the game.

| Need | Use | Look in |
| --- | --- | --- |
| Numeric fields | Global `u8`, `u16`, `u32`, `u64`, `i8`, `i16`, `i32`, `i64`, `f32` | `core/common/size_definitions.hpp` |
| Named events and keys | `brc::sid_t`, `brc::hashing_t::to_sid("jump")`, `NULL_SID` | `core/common/hashing.hpp` |
| Entity references | `brc::entity_id_t` for a live world slot, `brc::entity_guid_t` for persistent references | `core/runtime/world/ecs_defs.hpp` |
| Assets and rendering | `brc::resource_handle_t` for assets, `brc::gfx_handle_t` for backend objects, `brc::gpu_index_t` for bindless indices | `core/runtime/resources/resource_handle.hpp`, `core/gfx/` |
| Lists, maps, strings, views | Choose by [ownership and lifetime](memory.md) | `core/data/`, `core/memory/` |
| Text and collection helpers | `brc::string_util::split`, `replace_all`, `to_lower`, `brc::vector_util` | `core/data/string_util.hpp`, `core/data/vector_util.hpp` |
| Files, saves and streams | [File system and serializer](serialization.md) | `core/io/`, `core/serialization/` |

## Math and transforms

- Use `brc::vec2f_t`, `brc::vec3f_t`, `brc::vec4f_t`, `brc::quat_t`, `brc::mat4x3_t`, `brc::mat4x4_t`, `brc::aabb_t` and `brc::color_t` from `core/math/`. Use the type's own methods for normalization, dot products and interpolation. Avoid parallel vector structs, custom quaternion math and extra math libraries.
- For range checks use `brc::vec3f_t::distance_sqr(a, b) <= radius * radius` with a nonnegative radius. Check `core/math/math.hpp`, `easing.hpp` and `random.hpp` for `brc::math`, `brc::easing_t` and `brc::random` before writing helpers.
- Breach uses meters, seconds and right-handed Y-up coordinates with forward along negative Z. Verify angle units per call. `brc::quat_t::angle_axis` takes degrees while `brc::math::sin` expects radians. Use `brc::math::degrees_to_radians` for conversion.
- Use [world transforms and ECS queries](../guides/cpp_plugin.md). Prefer world setters for transform edits so the hierarchy stays synchronized. Check [physics ownership](../guides/physics_and_characters.md) before moving a simulated body or character.
