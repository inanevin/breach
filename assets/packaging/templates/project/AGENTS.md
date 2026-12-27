# Project Agent Instructions

This is a **Breach Engine** game project.

## Breach Engine Reference

Before editing gameplay C++ code (`Source/`) or assets (`assets/`), read:

1. `Intermediate/Agent/BREACH_AGENT.md` — Engine architecture, core rules, and guide index (auto-synced to the installed Breach SDK).
2. `Intermediate/Agent/sdk_paths.txt` — Local paths to the read-only Breach SDK headers/sources (`breach_sdk/include/brc/`), engine shader includes, `breach_mcp.exe`, and plugin build logs.
3. `Intermediate/Shaders/` — Read-only mirror of the engine HLSL includes (`stock_renderer/...`, `layout_defines.hlsl`, etc.) wired into `shadertoolsconfig.json` and `.vscode/settings.json` for IDE navigation.

## Breach MCP Server

The editor maintains `.mcp.json` and `.codex/config.toml` with a `breach` MCP server. When Breach Editor has this project open, prefer its live MCP tools to compile/reload C++ plugins (`plugin_compile`, `plugin_reload`), inspect reflection (`reflection_list_types`, `reflection_get_type`), author scenes/entities/components/prefabs (`entity_*`, `component_*`, `prefab_*`, `world_*`), import/create/edit assets, ragdolls, and sequences (`asset_*`, `ragdoll_create`, `sequencer_*`), run/step Play-in-Editor (`play_control`), read logs (`logs_read`), capture screenshots (`viewport_capture`), and cook packaged builds (`project_cook`).

## Game-Specific Notes

<!-- Add your own game architecture notes, conventions, and design rules below. The Breach editor will never overwrite this file. -->
