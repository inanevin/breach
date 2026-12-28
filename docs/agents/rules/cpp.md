# C++ coding style

[All guidelines](../index.md)

## Critical C++ Requirements

These two requirements are mandatory for every C++ change. Do not treat them as optional cleanup, and do not finish a task without checking every modified function for both rules.

### Stack-Local Initialization

- NEVER declare a stack-local variable without an initializer, even when the next statement immediately writes to it or passes it as an output parameter.
- For engine types with canonical initial values, always use the appropriate provided value. Examples include `vec2f_t::zero`, `vec3f_t::zero`, `vec3f_t::one`, `vec4f_t::zero`, `quat_t::identity`, and `mat4x3_t::identity`.
- Do not use `{}` or null/empty initialization for an engine type when an appropriate canonical `zero`, `one`, `identity`, or other initial value exists.
- For scalars, enums, pointers, containers, records, or other types without a suitable canonical engine initializer, provide an explicit meaningful initializer or use `{}` as the fallback.
- Before finishing, scan every modified function for declarations such as `vec3f_t value;`, `quat_t rotation;`, `f32 amount;`, or `my_type_t item;` and fix every occurrence.

### Vertical Whitespace

- Use a single blank line to separate visual blocks as well as distinct logical steps. Visual separation takes precedence over keeping an entire operation together.
- Separate a multiline declaration, initializer, assignment, or function call from neighboring statements with a blank line before and after it. Consecutive multiline resource-creation calls each get their own visual block. Keep the fields or arguments inside each statement together.
- Separate local `struct`, `class`, and `enum` definitions from neighboring statements with a blank line before and after the definition.
- Separate standalone control-flow statements (`if`, `for`, `while`, `do`, `switch`, and `try`) from neighboring statements with a blank line before and after the complete construct, including when the body is a single unbraced statement. An operation and its failure-check `if` are separate visual blocks, even though they are one logical operation. Statements after the check or loop also start after a blank line.
- Keep connected branches and clauses together: no blank lines between `if`/`else if`/`else`, `try`/`catch`, or the body and trailing `while` of a `do` loop. Do not add blank lines solely to separate `case`/`default` labels. Do not put blank lines just inside the start or end of a block, or between a control-flow header and its body.
- Keep runs of related single-line statements compact. Mixing declarations, assertions, assignments, calls, and state updates does not itself require blank lines. For example, keep a resource lookup, reference-count assertion, and decrement together. Likewise keep a descriptor's field assignments, name assignment, and creation call together when each is a single line.
- Group short statements by the immediate step they perform, not merely by the resource, subsystem, or overall operation they belong to. Separate preparing or clamping data from uploading it; keep the upload and its associated bookkeeping together. Separate shared command setup, each dispatch/draw step, and each synchronization/transition step, even when all of them work on the same resource.
- In command recording, keep a step's single-line constants declaration, constant/pipeline bindings, and dispatch/draw together. Put a blank line before the following barrier step and after it. Keep a single-line barrier declaration and its submission together. Apply the multiline-statement spacing rule when the barrier declaration spans multiple lines.
- Use a blank line when moving to a distinct phase, such as finishing texture setup and starting buffer setup. Do not split every small substep into its own group. Before finishing, reread each modified function for both visual separation around multiline statements/control flow and sensible grouping of short statements.

For example, keep the reference-count update together, then separate the retirement decision:

```cpp
render_resource_t& resource = _textures.get(handle);
BRC_ASSERT(resource.reference_count != 0);
--resource.reference_count;

if (resource.reference_count == 0)
    _request_q.enqueue({.kind = request_kind_e::destroy_texture, .render_handle = handle});
```

For resource creation, separate the multiline descriptor, the creation step, and the failure branch:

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

For data preparation, keep the field adjustments together, then separate the upload and history bookkeeping:

```cpp
exposure_data_t data{.settings = settings.auto_exposure, .reset_history = !_history_valid || _camera_id != settings.camera_id};
data.settings.min_ev = std::clamp(data.settings.min_ev, -16.0f, 16.0f);
data.settings.max_ev = std::clamp(data.settings.max_ev, data.settings.min_ev, 16.0f);
data.settings.middle_gray = std::max(data.settings.middle_gray, 0.001f);

BRC_MEMCPY(_pfd[frame_index].mapped, &data, sizeof(data));
_camera_id = settings.camera_id;
_history_valid = true;
```

For command recording, give the local type its own block, and separate dispatch steps from barrier steps:

```cpp
struct histogram_constants_t
{
    gpu_index_t input = NULL_GPU_INDEX;
    gpu_index_t output = NULL_GPU_INDEX;
    u32 clear = 0;
};

const histogram_constants_t clear_constants{.input = lighting_index, .output = _histogram_uav_index, .clear = 1};
backend.cmd_bind_constants_compute(cmd, {.data = &clear_constants, .offset = constant_rp0, .count = 3, .param_index = 0});
backend.cmd_bind_pipeline_compute(cmd, {.pipeline = _histogram_shader});
backend.cmd_dispatch(cmd, {.group_size_x = 1, .group_size_y = 1, .group_size_z = 1});

const barrier_t cleared{.texture = _histogram, .flags = barrier_flags::baf_is_texture | barrier_flags::baf_is_uav};
backend.cmd_barrier(cmd, {.barriers = &cleared, .barrier_count = 1});

const histogram_constants_t build_constants{.input = lighting_index, .output = _histogram_uav_index, .clear = 0};
backend.cmd_bind_constants_compute(cmd, {.data = &build_constants, .offset = constant_rp0, .count = 3, .param_index = 0});
backend.cmd_dispatch(cmd, {.group_size_x = (static_cast<u32>(size.x) + 31) / 32, .group_size_y = (static_cast<u32>(size.y) + 31) / 32, .group_size_z = 1});
```

## Coding Style

- Keep `if` conditions short and easy to read. Do not combine multiple operations and failure checks into a long expression with mixed `&&`, `||`, and negations. Store operation results in clearly named `const bool` locals and check each failure separately.
- When an operation should only run under a condition, use an explicit `if` statement. Preserve evaluation order and short-circuit behavior when splitting complex conditions; do not accidentally make conditional operations unconditional.
- Omit braces around a single-statement `if`, `else`, `for`, or `while` body. Put the statement on its own indented line. Use braces for multiple statements or when needed to disambiguate nested control flow. An explicit `if` statement does not imply a braced block.
- Follow the existing snake_case naming style for types, functions, variables, files, and enum values.
- Type names commonly use `_t` suffixes, for example `resource_t`, `dx12_backend_t`, `pool_handle_t`.
- Enum types (both plain `enum` and `enum class`) use the `_e` suffix instead of `_t`, for example `format_e`, `resource_type_e`, `window_event_type_e`. Do not use `_t` for enum types — that suffix is reserved for non-enum type names. Enum value names remain plain snake_case (e.g. `format_e::r8_unorm`).
- Use a leading underscore for private data members, for example `_device`, `_resources`, `_free_list_head`.
- When adding member variables to structs or classes, try to order them by decreasing size/alignment so padding stays compact, unless a different order is required for API compatibility, initialization dependencies, or clearer ownership grouping.
- Prefer existing engine integer aliases and typedefs such as `u8`, `u16`, `u32`, `u64`, `i16`, `f32`, `gfx_handle_t`, and similar project-defined types.
- For values that hold a GPU descriptor / bindless index (e.g. the result of `get_texture_gpu_index`, `get_resource_gpu_index`, or anything stored to be read by a shader as a descriptor index), always use `gpu_index_t`. Do not declare these as `u32`, even though `gpu_index_t` is a `u32` alias today — the name carries the intent that the value is a GPU-side index, not an arbitrary integer. This applies to local variables, struct fields, function parameters, and return types.
- Prefer existing containers and helpers such as `vector_t`, `inplace_vector_t`, `span_t`, `string_t`, pool allocators, and engine memory helpers when they match the surrounding code.
- Prefer C++23 designated initialization with braces when applicable, including direct call-site initialization like `surface.ui->init({.user_ui_scale = 1.0f, .dpi_scale = surface.runtime->monitor_info.dpi_scale, .max_widgets = 2048});`. If the object needs to live on the stack, prefer `const my_type_t value{.field = x, .other = y};`. Only use the classic mutable pattern (`my_type_t value = {}; value.field = x;`) when brace initialization is not possible or the object genuinely needs to be mutated after initialization.
- For designated initializer objects inside initializer lists, add a trailing comma after the last field assignment. This keeps clang-format from collapsing reflected field tables and similar lists onto single lines.
- Do not add implementation comments inside `.cpp` files or function bodies explaining what code does.
- Exception: in large functions and complicated flows, add short one-line comments at the main steps. Write them in simple, everyday, casual language, and begin each comment with a lowercase letter.
- Do not delete existing comments while editing code unless the user explicitly asks you to remove them.
- Do not add call-site parameter-name comments such as `/*input=*/false`; pass the argument plainly.
- Exception: XML API documentation comments (`/// <summary>`) on classes, structs, enums, fields, and public APIs in headers are governed by [API documentation](documentation.md).
- Exception: section-divider comments inside class bodies (see [class layout](headers.md#class-layout)) are part of the layout, not prose. Preserve them.
- Getter functions must always be prefixed with `get_`, for example `get_device()`, `get_swapchain()`, `get_resource_count()`.
- Getters that return a bool or check a condition must be prefixed with `is_`, for example `is_valid()`, `is_ready()`, `is_empty()`.
- These getter naming rules apply to classes only. Data structure types (containers, span/string/vector-like types, and other std-style building blocks) should follow std conventions instead, for example `size()`, `empty()`, `data()`, `begin()`.
- Define trivial class accessors inline in the header. Do not add one-line `.cpp` definitions for simple member returns, span views, singleton/controller access, or pool lookups. If a subsystem is already exposed, do not add duplicate pass-through convenience getters for nested state.
- For constants or tweak variables that are only needed inside a `.cpp` or `.hpp` file, prefer `#define BLA_BLA ...` placed inside `namespace brc` or the namespace that owns the class/code. If that configuration needs to be accessed from outside the `.cpp` file or outside the class, only then prefer `static inline constexpr` inside the relevant class or struct.
- Named compile-time constants (`constexpr` / `inline constexpr` at namespace scope, and `static constexpr` data members of classes/structs) use `UPPER_SNAKE_CASE`, for example `FONT_WIRE_MAGIC`, `SHADER_WIRE_VERSION`, `TEXTURE_MAX_MIPS`, `RESOURCE_TYPE_MAX`, `INVALID_ID_U32`. This applies regardless of the underlying type (integers, hashes, sizes, magic numbers, sentinel ids, etc.). Exceptions: function-local `constexpr` variables and template metaprogramming traits (`_v` aliases, `::value`) follow surrounding std-style conventions and stay snake_case.

## Unused Parameters

- Name every function parameter in both declarations and definitions, even when unused. Unused-parameter warnings are acceptable.
- NEVER cast an unused parameter to `void` to suppress a warning. This includes `(void)param;`, `void(param);`, and `static_cast<void>(param);`. Leave the parameter unused, including in game plugin templates and empty callbacks.
