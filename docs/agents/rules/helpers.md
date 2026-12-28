# Helper reuse

[All guidelines](../index.md)

Search [data utilities](../../../breach_core/src/brc/core/data), [math](../../../breach_core/src/brc/core/math) and [I/O](../../../breach_core/src/brc/core/io) before adding a helper.

- Do NOT invent local helper functions in anonymous namespaces inside `.cpp` files when an equivalent already exists in the codebase. Before writing any utility helper (string ops, math, hashing, format conversion, file I/O, container manipulation, etc.), search the repo for an existing function that does the same thing and use it.
- If no suitable helper exists, do not silently add a private one in an anonymous namespace. Add it to the appropriate shared header/source (e.g. `string_util`, `vector_util`, `char_util`, the relevant `*_util` or common module) so it can be reused, and tell the user that you added it and where.
- Anonymous-namespace helpers are reserved for genuinely file-local logic that has no reuse value. The default answer is "find or add it in shared code", not "drop another copy in this `.cpp`".
- Do not write one-line helper functions. Inline the expression at the call site unless the helper has real logic, multiple meaningful operations, or a clear type/ownership boundary that cannot be expressed cleanly inline.
- Do not write tiny local accessor wrappers around singleton/global/context lookups such as `editor_app_t::get().get_runtime().get_world(handle)` or `resource_manager_t::get()`. Adding a `BRC_ASSERT` before a one-line return does not make the helper acceptable; assert at the call site only when the call site genuinely needs that contract check, otherwise inline the lookup directly.
- Small invariant or validity utilities that belong to a data type are fine as member functions on the struct itself, for example `desc.is_valid()` checking that required fields are set. Prefer this over repeated inline condition chains or anonymous-namespace `is_x_valid` wrappers.
- Do not write tiny anonymous-namespace wrappers around a single-call-site one-liner. If the body is one or two lines, has only one caller, and would not benefit a reader by being named (e.g. a trivial vector search, a flag check, a simple comparison), inline it at the call site. Reserve named local helpers for genuinely reusable file-local logic (used in two or more places) or for converters/maps that earn their name (e.g. `log_level_to_color`, enum-to-string switches).
- For "find in vector", "check exists in vector", "erase first match in vector" patterns, use `std::find` (equality) or `std::find_if` (predicate) directly at the call site instead of writing a local helper. Example:
  ```cpp
  auto it = std::find(vec.begin(), vec.end(), target);

  if (it != vec.end())
      vec.erase(it);

  auto it2 = std::find_if(vec.begin(), vec.end(), [&](const T& v) { return v.id == target; });
  ```
  Do not wrap these in a `contains_x` / `remove_x` / `toggle_x` helper in an anonymous namespace.
