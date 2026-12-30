/*
This file is a part of breach_engine: https://github.com/inanevin/breach
Copyright [2025-] Inan Evin

Breach is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, version 3 of the License.

Breach is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Breach. If not, see <https://www.gnu.org/licenses/>.

As an additional permission under section 7 of GPLv3, the copyright
holders grant the Breach Game Linking Exception, version 1.0,
in GAME-LINKING-EXCEPTION.md.

*/

#pragma once

#include "editor/editor_exports.hpp"

#include <brc/core/data/string.hpp>

namespace brc
{
	class BRC_EDITOR_API editor_project_workspace_sync_t final
	{
	public:
		editor_project_workspace_sync_t()												   = delete;
		~editor_project_workspace_sync_t()												   = delete;
		editor_project_workspace_sync_t(const editor_project_workspace_sync_t&)			   = delete;
		editor_project_workspace_sync_t& operator=(const editor_project_workspace_sync_t&) = delete;

		static void sync_shader_workspace(const string_t& project_dir, const string_t& intermediate_path);
		static void sync_agent_workspace(const string_t& project_dir, const string_t& intermediate_path, const string_t& assets_path, const string_t& sdk_path, const string_t& cmake_path, const string_t& build_path);

	private:
		static void sync_codex_config(const string_t& project_dir, const string_t& abs_project_dir, const string_t& abs_mcp_exe);
		static void sync_mcp_config(const string_t& project_dir, const string_t& abs_mcp_exe);
		static void sync_shader_tools_config(const string_t& project_dir);
		static void sync_vscode_shader_settings(const string_t& project_dir);
	};
}
