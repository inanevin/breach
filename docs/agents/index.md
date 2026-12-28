# Breach coding guidelines

These rules apply to contributors and coding agents working on the engine. Read the [contribution policy](../../CONTRIBUTING.md#ai-use) for guidance on AI assistance in the runtime and editor.

## Project context

- Breach is a high-performance 3D game engine. Treat cache locality, memory use and predictable frame times as design requirements.
- Keep the runtime independent of the editor. Do work once at import or cook time when the game only needs the result.
- Read the nearest comparable implementation before choosing names, ownership, storage or API shape. Reuse existing engine types and helpers.
- Keep changes focused. Avoid broad refactors, dependency churn and convenience wrappers without a clear performance or maintenance benefit.
- Only implement backward compatibility when explicitly requested. This includes migrations, legacy field fallbacks, compatibility shims and support for old formats.

## Required reading

Read each applicable rule file in full before making changes or reviewing code. If the task expands, read the additional rules before continuing. Markdown links are relative to this page. Paths in commands are relative to the repository root.

For **every C or C++ change**, read all six files.

1. [C++ style, initialization and spacing](rules/cpp.md)
2. [Build, formatting and license headers](rules/build.md)
3. [Contracts, APIs and ownership](rules/contracts.md)
4. [Performance and memory](rules/performance.md)
5. [Helper reuse](rules/helpers.md)
6. [Logging](rules/logging.md)

Additional rules apply by task, including when no existing C++ file changes.

| Task | Required rules |
| --- | --- |
| Change headers, include directives or class declarations | [Headers and class layout](rules/headers.md) |
| Write or update public header XML comments or audit public APIs | [API documentation](rules/documentation.md) |
| Change JSON conversion, reflection deserialization or document loading | [JSON and document boundaries](rules/json.md) |
| Change editor panels, widgets, UI code or draw ordering | [Editor and UI](rules/ui.md) |
| Change build files, add or remove source files, or create tests | [Build, formatting and license headers](rules/build.md) |

## Before submitting

- Check **every modified C++ function** for [stack-local initialization](rules/cpp.md#stack-local-initialization) and [vertical whitespace](rules/cpp.md#vertical-whitespace).
- Review the diff for unrelated files, temporary logging and accidental copies.
- [Build](../../README.md#building--minimum-requirements) the affected targets, exercise the changed behavior and record the results. Mention any checks you could not run.

## Local agent setup

Each contributor can create a personal `AGENTS.md` at the repository root. Git ignores that file. Start it with the following instruction and add your own workflow preferences below it.

```md
Before starting any task, read and follow [the shared Breach guidelines](docs/agents/index.md).
Read every applicable rule file linked there in full before editing or reviewing code.
```
