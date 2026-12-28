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

#include "editor/editor_layout.hpp"

#include <brc/core/common/size_definitions.hpp>
#include <brc/core/common/type_id.hpp>
#include <brc/core/data/string.hpp>
#include <brc/core/runtime/project/project_settings.hpp>

namespace brc
{
	struct editor_project_runtime_t
	{
		string_t path;
		string_t assets_path;
		string_t cache_path;
		string_t game_assets_path;
		string_t cook_path;
		string_t intermediate_path;
		string_t library_path;
		string_t plugin_source_path;
		string_t plugin_intermediate_path;
		string_t plugin_library_path;
		string_t name;
	};

	struct editor_project_settings_data_t
	{
		project_settings_t project_settings = {};
		sid_t			   last_world_guid	= NULL_SID;

		void normalize(const editor_project_settings_data_t* previous = nullptr);

		bool operator==(const editor_project_settings_data_t&) const = default;
	};

	struct BRC_EDITOR_API editor_project_t
	{
		static constexpr u32 WIRE_VERSION = 0;

		static editor_project_t& get()
		{
			static editor_project_t instance = {};

			return instance;
		}

		editor_project_runtime_t	   _runtime = {};
		editor_project_settings_data_t settings = {};
		editor_layout_t				   layout	= {};

		bool					save(const char* path);
		bool					try_load(const char* path);
		void					prepare_plugin_workspace() const;
		bool					ensure_plugin_project(string_t& diagnostics);
		void					refresh_runtime(const char* path);
		static bool				try_validate(const char* path);
		static editor_project_t make_default_project(const char* path);
	};

	BRC_DEFINE_TYPE_ID(editor_project_settings_data_t);
	BRC_DEFINE_TYPE_ID(editor_project_t);

	struct editor_project_reflection_t
	{
		editor_project_reflection_t();
	};

}
