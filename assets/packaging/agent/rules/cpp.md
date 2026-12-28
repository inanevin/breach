# Game C++ style

[Project guidelines](../index.md)

Use the closest implementation in `Source/` and the corresponding public SDK headers as examples. Keep changes focused. Prefer the public engine API over new dependencies, utility layers and copies of SDK implementation files.

## Names and headers

- Put game types in `namespace game`. Qualify engine symbols with `brc::`. Keep `BRC_DEFINE_TYPE_ID(game::...)` specializations in `namespace brc` as shown in `Source/game_components.hpp`.
- Use `snake_case` for files, variables, functions and enum values. Use `_t` for types, `_e` for enums, leading underscores for private fields and `UPPER_SNAKE_CASE` for namespace and class constants. Use `get_` for accessors and `is_` for boolean queries. Keep trivial accessors inline.
- Name every parameter in declarations and definitions, including unused callback parameters. Leave unused parameters alone. Avoid casts to `void` to silence warnings.
- Include the matching game header first, neighboring game headers with quotes, then `<brc/core/...>` headers, editor headers where applicable and third-party headers last. Include the declarations the plugin needs explicitly. Forward declare incomplete types where possible.
- Keep gameplay headers independent of editor headers. Put tools under `Source/editor/`. Guard shared editor includes, calls and registrations with `#ifdef BRC_EDITOR`. Check the [build configurations](../guides/editor_and_workflows.md) when changing dependencies.
- Mark leaf classes `final`. Make copy and ownership policy explicit for owners. Keep reflected records simple and preserve their field layout. Preserve existing comments and named regions. Use `#pragma region` and `#pragma endregion` for class sections. Use short lowercase comments for major steps in complex code. Document non-obvious units, ownership and preconditions on declarations.

## Function bodies

Initialize **every stack local at declaration**, including output parameters. Use canonical values such as `brc::vec3f_t::zero`, `brc::vec3f_t::one`, `brc::quat_t::identity` and `brc::mat4x3_t::identity`. Use meaningful defaults or `{}` when no canonical value applies. Prefer `const` and designated initialization for aggregates. Keep a trailing comma on multiline field lists.

Keep conditions short. Store fallible operations in named results when needed. Preserve short-circuit evaluation. Put one unbraced statement on its own indented line. Use braces for multiple statements or ambiguity.

Group related single-line operations. Leave one blank line around complete control-flow blocks, multiline statements and local type definitions, including between an operation and its failure check. Keep connected branches together. Avoid blank lines just inside braces.

```cpp
void reset_local_pose(brc::world_t& world, brc::entity_guid_t optional_target)
{
    const brc::entity_id_t entity = world.find_by_guid(optional_target);

    if (entity == brc::NULL_ENTITY_ID)
        return;

    world.set_entity_pos_local(entity, brc::vec3f_t::zero);
    world.set_entity_rot_local(entity, brc::quat_t::identity);
    world.set_entity_scale_local(entity, brc::vec3f_t::one);
}
```

Before finishing, reread every changed function for initialization, spacing, unnecessary copies and allocations.
