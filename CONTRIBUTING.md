# Contributing to Breach

Bug reports, small fixes and design discussions are welcome. Breach targets performance-sensitive 3D desktop games. When proposing a feature, describe the game or editor workflow it helps and what it costs a game that never uses it.

## Reporting a bug

[Search existing issues](https://github.com/inanevin/breach/issues?q=is%3Aissue) and add new details to a matching report. Otherwise, [open a bug report](https://github.com/inanevin/breach/issues/new?template=bug_report.yml). Include your build, the shortest steps that reproduce the problem, what you expected and what happened. If a change broke something, the last working commit helps.

For a crash, include the first error and a call stack if available. For a rendering issue, include the GPU, driver and a screenshot. Strip private data from logs and only share assets you have permission to publish.

## AI use

**No vibe-coded commits.** You own the design, implementation and testing of everything you submit. Be ready to explain your choices, the lifetime of the data you touch and the cost of the change. A successful build alone doesn't establish that a change belongs in the engine.

- **Core and runtime** — We strongly prefer hand-written code without AI assistance. This includes shared engine code, rendering, shaders, physics, memory management and other code that ships with or runs in a game.
- **Editor** — AI assistance is welcome for repetitive work such as widget and panel code. Follow the [coding guidelines](docs/coding-guidelines/index.md) and the patterns in the surrounding subsystem. Review every line and exercise the workflow in the editor yourself.
- If an editor feature needs a runtime change, apply the runtime guidance to that part. Mention any AI-assisted implementation in the pull request so reviewers know which parts to look at closely.

## Preparing a change

1. For a new subsystem, dependency, public API or file format change, [open an issue](https://github.com/inanevin/breach/issues/new) to discuss the trade-offs before investing in a large patch.
2. Follow the [build instructions](README.md#building--minimum-requirements) and read the [coding guidelines](docs/coding-guidelines/index.md). Find a comparable implementation in the same subsystem.
3. Keep the diff focused. Separate unrelated cleanup, formatting and dependency changes. Leave out compatibility layers and migrations unless they were explicitly requested.
4. Build the affected targets and test the behavior. For a fix, reproduce it first and repeat the same steps after the change. For editor changes, check saving, reopening, undo and redo where applicable.
5. Explain the problem, approach and verification in your pull request. Include screenshots for visual changes. For performance claims, include comparable before and after measurements with the same scene, build configuration and hardware. Note any checks you couldn't run.

Keep license headers and third-party notices intact. Review the [GPLv3 license](LICENSE) and [Breach Game Linking Exception](GAME-LINKING-EXCEPTION.md) before contributing, particularly section 7 of the exception for modifications.
