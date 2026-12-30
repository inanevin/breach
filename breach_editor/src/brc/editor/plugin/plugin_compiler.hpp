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

#include <brc/core/common/size_definitions.hpp>
#include <brc/core/data/string.hpp>

namespace brc
{
	struct plugin_binary_stamp_t
	{
		u64 write_time = 0;
		u64 size	   = 0;

		bool operator==(const plugin_binary_stamp_t& other) const = default;
	};

	enum class plugin_stage_state_e : u8
	{
		failed,
		retry,
		unchanged,
		ready,
	};

	struct plugin_compile_result_t
	{
		string_t			  diagnostics;
		plugin_binary_stamp_t stamp		= {};
		i32					  exit_code = -1;
		bool				  success	= false;
	};

	struct plugin_stage_result_t
	{
		string_t			  game_path;
		string_t			  diagnostics;
		plugin_binary_stamp_t stamp = {};
		plugin_stage_state_e  state = plugin_stage_state_e::failed;
	};

	struct plugin_ide_session_t
	{
		u64 creation_time = 0;
		u32 process_id	  = 0;
	};

	class BRC_EDITOR_API plugin_compiler_t final
	{
	public:
		plugin_compiler_t()											 = delete;
		~plugin_compiler_t()										 = delete;
		plugin_compiler_t(const plugin_compiler_t& other)			 = delete;
		plugin_compiler_t& operator=(const plugin_compiler_t& other) = delete;

		static const char*			   get_shared_library_extension();
		static const char*			   get_executable_extension();
		static const char*			   get_cmake_relative_path();
		static const char*			   get_mcp_relative_path();
		static const char*			   get_ide_name();
		static plugin_compile_result_t compile(const char* build_directory, const char* output_game_dll, const char* configuration, bool clean = false);
		static plugin_stage_result_t   stage(const char* output_game_dll, const char* shadow_directory, const plugin_binary_stamp_t& previous_stamp);
		static bool					   open_project(const char* solution_path, plugin_ide_session_t& session, string_t& diagnostics);
		static bool					   set_debugging(const char* solution_path, const plugin_ide_session_t& session, bool enabled, string_t& diagnostics);

#ifdef BRC_PLATFORM_WINDOWS
	private:
		static bool run_visual_studio(const char* solution_path, const string_t& arguments, string_t& diagnostics);
#endif
	};
}
