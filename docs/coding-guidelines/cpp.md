# C++ style and headers

[All guidelines](index.md) · [Memory, contracts and errors](runtime.md)

## Types and names

- Use `snake_case` for files, functions, types, variables and enum values. Use `_t` for ordinary types, `_e` for enums and a leading underscore for private data members.
- Use project aliases such as `u32`, `f32` and `gfx_handle_t`. Use `gpu_index_t` for every GPU descriptor index, including parameters and return types.
- Use `get_` for class accessors and `is_` for boolean queries. Containers follow standard conventions like `size()` and `empty()`. Keep trivial accessors inline in the header.
- Name every parameter in declarations and definitions. Leave unused parameters alone, including those in empty plugin callbacks. Avoid casts to `void` to silence warnings.
- Name namespace and class constants in `UPPER_SNAKE_CASE`. Local constants and template traits use `snake_case`. Follow the surrounding namespace's convention for file-only defines. Use `static inline constexpr` on the owning type for shared configuration.

## Initialization and control flow

Initialize **every stack local at declaration**, including output parameters. Use the engine's canonical values where available, such as `vec3f_t::zero`, `vec3f_t::one` and `quat_t::identity`. Otherwise use a meaningful value or `{}`.

Prefer `const` and C++23 designated initialization when the values are known up front. Keep a trailing comma after the final field in designated initializer lists. Use a mutable local when the operation actually changes it.

Keep conditions short. Give fallible operations clear result names and check each failure separately. Preserve evaluation order and short-circuiting. Omit braces for one statement on its own indented line unless nested control flow would be ambiguous.

## Vertical spacing

Keep related single-line operations together. Add one blank line between steps and on either side of multiline statements, local type definitions and complete control-flow blocks. Even a single-line failure check gets its own block.

```cpp
texture_desc_t desc{
    .texture_format = format_e::r32_uint,
    .initial_states = resource_state_non_ps_resource,
    .size = {256, 1},
    .flags = texture_flags_e::tf_sampled | texture_flags_e::tf_gpu_write | texture_flags_e::tf_is_2d,
    .views = {{.type = view_type_e::sampled}, {.type = view_type_e::gpu_write}},
    .view_count = 2,
};

desc.set_name("world_exposure_histogram");
_exposure_histogram = backend.create_texture(desc);

if (_exposure_histogram.is_null())
{
    BRC_ERR("failed to create exposure histogram");
    throw std::runtime_error("failed to create exposure histogram");
}

_exposure_histogram_index = backend.get_texture_gpu_index(_exposure_histogram, 0);
_exposure_histogram_uav_index = backend.get_texture_gpu_index(_exposure_histogram, 1);
```

Keep connected clauses together, including `else`, `catch` and the trailing `while` of a `do` loop. Avoid blank lines inside block edges or between a condition and its body. In command recording, group bindings with their draw or dispatch. Give the following barrier its own block.

## Headers and class layout

- Prefer forward declarations when a complete type is unnecessary. Keep heavy dependencies in implementation files. Check the precompiled header before adding standard includes.
- In a `.cpp`, include its matching header first, then neighboring headers, the local subsystem, broader `<brc/...>` headers and finally vendors. Use quotes for local includes.
- Mark leaf classes `final`. For non-copyable owners, group the constructor, destructor and deleted copy operations at the top. Leave plain records and value types copyable where intended.
- Follow [resource_manager_t](../../breach_core/src/brc/core/runtime/resources/resource_manager.hpp) for section dividers, lifetime methods, queries and accessors. Preserve existing sections. Avoid adding dividers to unrelated headers.
- Keep existing comments. In long implementations, short lowercase comments can mark major steps. Avoid narrating statements or inserting argument-name comments at call sites.

## API documentation

Use XML comments on public and protected declarations in `.hpp` files. Explain units, coordinate conventions, ownership, invalidation, thread affinity and failure behavior where relevant. Leave a blank line after each documented declaration. Skip obvious field and getter descriptions.

```cpp
/// <summary>Returns the active state's elapsed time in seconds.</summary>
f32 get_elapsed_time() const;

/// <summary>[Engine Internal] Releases GPU resources while the render thread is idle.</summary>
void uninit();
```

Start the summary with `[Engine Internal]` if game code must avoid the API. Leave game-facing summaries unmarked. Match `<param>` names to the declaration and use `<returns>` or `<remarks>` for details callers need. Keep documentation out of definitions in `.cpp` files. Check callers across core, editor, game and plugins before narrowing visibility. Raise any breaking API change separately.
