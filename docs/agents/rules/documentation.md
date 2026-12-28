# API documentation comments

[All guidelines](../index.md)

Public headers in `breach_core` use C#-style XML documentation comments (`/// <summary>...</summary>`) so Visual Studio IntelliSense renders hover tooltips cleanly and Doxygen can generate API references from the same headers.

## Visibility & Audience Tags

Classify every documented type and public function into one of two tiers:

- **Public API (unmarked)**: Fair game for game plugins, gameplay code, and custom engine extensions. No tag prefix needed.
- **`[Engine Internal]`**: Exposed publicly only for engine subsystems or the editor (e.g., `init`, `uninit`, `tick`, teardown hooks, internal backend/registry types). External/game code must not call it.

Put `[Engine Internal]` at the **very beginning** of `<summary>` so IDE hover tooltips surface the warning immediately without expanding `<remarks>`.

## XML Tag Style

- Use `/// <summary>`, `/// <param name="...">`, `/// <returns>`, and (sparingly) `/// <remarks>` for extended notes.
- Match the parameter names in `<param name="...">` exactly to the declaration.
- Always separate documented declarations (functions, types, and documented struct/enum members) with a blank line after each documented declaration so headers stay airy and readable. Never stack documented functions or documented struct fields back-to-back without blank lines.
- Only document individual struct fields or enum values when the meaning, units, range, or side effects are genuinely ambiguous or important (for example, a field ignored after creation, a non-obvious unit/coordinate space, or an internal-only flag). Leave self-evident fields and enum entries uncommented.
- Keep single-line and multiline summaries consistent within each file.

```cpp
/// <summary>Returns the active state's elapsed time in seconds.</summary>
f32 get_elapsed_time() const;

/// <summary>[Engine Internal] Releases GPU resources while the render thread is idle.</summary>
void uninit();
```

## Signal Over Noise

- Do not restate the symbol name (e.g., avoid `/// Gets the bus volume.`). Document what the signature cannot tell the caller:
  - **Units, ranges, and coordinate conventions** (seconds vs milliseconds, linear vs dB, meters, radians vs degrees, normalized vectors, handedness/forward axis).
  - **Ownership and lifetime** (who destroys returned handles/pointers, handle invalidation, dangling-pointer bounds).
  - **Contracts and preconditions** (what asserts on invalid handles/indices, required initialization state, thread affinity such as main-thread-only).
  - **Failure semantics** (what is returned on failure, e.g. `false`, null handle, empty string, vs asserting on programmer error).
- For trivial self-explanatory getters (`is_init()`, `size()`, `empty()`, `data()`, `begin()`) or obvious arithmetic operators on math/container types, keep the comment to a single concise line or omit it if it adds pure noise.
- Document classes, structs, enums, and public/protected APIs in `.hpp` headers only — do not duplicate doc comments onto `.cpp` definitions.
- Follow the [C++ style rules](cpp.md#coding-style) for implementation comments in `.cpp` files.

## Visibility & API Audit While Documenting

- When auditing a header, verify whether every `public` method is actually called outside the class across `breach_core`, `breach_editor`, `breach_game`, plugins and any demos.
- Move methods that are only called internally by the class (or unused dead helpers, if clearly internal) to `private` when safe.
- Do not break APIs silently to fix design annoyances while documenting; log API paper cuts (inconsistent naming/units, missing `const`, leaky internal types, awkward ownership, etc.) in `docs/api_paper_cuts.md` for dedicated follow-up review.
