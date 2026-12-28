# Headers and class layout

[All guidelines](../index.md)

## Compile Time And Headers

- Treat compile time as an important repository-wide constraint, especially in frequently included engine headers.
- Seriously consider the cost of every new `#include`, particularly when adding includes to public headers, core engine headers, or other widely transitively included files.
- Prefer forward declarations over includes when a complete type is not required at the point of declaration.
- Avoid API and type patterns that force extra header inclusion in places that are frequently included.
- Keep dependencies narrow and local: include heavy or optional headers in `.cpp` files when possible instead of pushing them into shared headers.
- Do not add standard-library headers such as `<algorithm>`, `<cstring>`, `<vector>`, `<string>`, or similar to engine/editor files by default. The project PCH already provides common standard headers; add a standard header only after seeing a real compile issue that requires it.
- Keep include directives organized by ownership and context. In `.cpp` files, include the matching relative header first, then other headers from the same folder/path, then nearby project-context headers with quotes (for example editor `.cpp` files should include editor headers before broader engine headers), then `brc` headers with angle brackets, then vendor/third-party headers last, including bundled `brc` vendors.

## Class Layout

- Follow the layout used by [`resource_manager_t`](../../../breach_core/src/brc/core/runtime/resources/resource_manager.hpp) and similar engine classes when authoring or editing class headers.
- Mark classes `final` unless they are explicitly intended as a base. Most engine classes are leaf types — put `final` on the class definition.
- Declare the special members explicitly at the top of the class when they communicate ownership or copy intent, even if the body is `= default` or `= delete`. For a non-copyable class, write all four lines together as one block:
  ```cpp
  resource_manager_t()                                           = default;
  ~resource_manager_t()                                          = default;
  resource_manager_t(const resource_manager_t& other)            = delete;
  resource_manager_t& operator=(const resource_manager_t& other) = delete;
  ```
  This block exists to make ownership obvious at a glance. Do not omit it just because the compiler would generate the same definitions implicitly.
- Do not add fake `= delete`s to a type that is genuinely meant to be copied or moved. If a class is value-like and copies are part of its design, leave the special members implicit (or only declare the ones whose body is non-trivial). Plain POD-style structs do not need this block at all.
- Group public member functions into named sections separated by comment-block dividers in the same style as `resource_manager.hpp`:
  ```cpp
  // -----------------------------------------------------------------------------
  // lifetime
  // -----------------------------------------------------------------------------
  ```
  Common section names already in use: `lifetime` (init/uninit/flush/wait), `impl` (the primary feature surface), `queries` (state checks, lookups), `accessors` (`get_`/`is_` functions). Use names that match existing files in the same area; introduce a new section name only when none of the existing ones fit.
- Preserve existing section dividers when modifying header files. **Do not delete `// ----`-style section blocks while editing.** Place new functions inside the most appropriate existing section. If a header has no sections, leave it alone; if it has sections, the structure is intentional and must stay intact.
