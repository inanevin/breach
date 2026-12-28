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
- Group public member functions in named regions as in `resource_manager.hpp`. Keep the directives at column one and leave a blank line between each directive and the members it encloses. Comment dividers can appear in Visual Studio Quick Info alongside the next member's XML documentation.
  ```cpp
  #pragma region lifetime

          void init();
          void uninit();

  #pragma endregion
  ```
  Common region names include `lifetime` (init/uninit/flush/wait), `impl` (the primary feature surface), `queries` (state checks, lookups) and `accessors` (`get_`/`is_` functions). Reuse names from nearby headers when they fit.
- Close each region before the next region, access specifier or end of the class. Preserve existing regions and place new functions in the appropriate one. Leave headers without sections ungrouped.
