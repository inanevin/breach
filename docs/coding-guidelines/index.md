# Breach coding guidelines

These guidelines apply to contributors and coding agents. Start with the [contribution policy](../../CONTRIBUTING.md#ai-use). Read the implementation nearest to your change and follow its ownership, storage and naming conventions. If your checkout includes local agent instructions, follow them as well.

## Find the relevant rules

| When changing | Read |
| --- | --- |
| Any C++ code | [C++ style and headers](cpp.md) and [Memory, contracts and errors](runtime.md) |
| Public interfaces | [API documentation](cpp.md#api-documentation) |
| JSON, reflection or loading | [Document boundaries](editor.md#document-boundaries) |
| Editor panels, widgets or drawing | [Editor and UI](editor.md) |

Keep the runtime independent of the editor. If a change touches both, identify what the game needs at run time and what can be done once at import or cook time. Keep the latter in the tools. Avoid broad refactors, new dependencies and compatibility code for old formats unless the work explicitly calls for them.

## Build and review

- Follow the [build instructions](../../README.md#building--minimum-requirements). After adding or removing a C or C++ source or header, run `cmake -S . -B _build` again from the repository root. Several targets collect files at configure time.
- Begin every new C++ source and header with the full comment from [the license header template](../../gpl3.sln.licenseheader). Preserve existing headers unless updating them is part of the task.
- Keep local test sources and test build files ignored. Remove temporary CMake targets and options after testing, then configure again.
- Leave C and C++ formatting to the repository's pre-commit hook. Avoid manual formatting passes.
- Before submitting, reread **every modified function** for initialized locals and vertical spacing. Check the diff for unrelated files, temporary logging and accidental copies. Build and exercise the changed path and record the results.
