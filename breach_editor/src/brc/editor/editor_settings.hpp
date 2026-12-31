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

#include "editor/assets/editor_glb_importer.hpp"
#include "editor/editor_project_cook_options.hpp"
#include "editor/world/editor_world_view_settings.hpp"

#include <brc/core/data/hash_map.hpp>
#include <brc/core/data/vector.hpp>
#include <brc/core/runtime/resources/audio_cook.hpp>
#include <brc/core/runtime/resources/cubemap_cook.hpp>
#include <brc/core/runtime/resources/texture_cook.hpp>
#include <brc/core/vendor/nhlohmann/json.hpp>

namespace brc
{
	struct editor_project_settings_data_t;

	struct editor_import_settings_t
	{
		texture_cook_config_t texture = {};
		audio_cook_config_t	  audio	  = {};
		cubemap_cook_config_t cubemap = {};
		glb_cook_config_t	  glb	  = {};
	};

	struct BRC_EDITOR_API editor_settings_configurable_t
	{
		editor_world_view_settings_t world_view_settings = {};
		f32							 editor_ui_scale	 = 1.0f;

		void normalize();

		bool operator==(const editor_settings_configurable_t&) const = default;
	};

	struct editor_panel_window_size_t
	{
		// logical pixels; zero means no saved size
		f32 width  = 0.0f;
		f32 height = 0.0f;
	};

	struct editor_recent_project_t
	{
		string_t path		 = {};
		i64		 last_opened = 0;
	};

	struct BRC_EDITOR_API editor_settings_t
	{
		static constexpr u32 WIRE_VERSION			= 0;
		static constexpr u32 RECENT_PROJECTS_MAX	= 20;
		static constexpr f32 WIDGET_SIDE_MIN_RATIO	= 0.14f;
		static constexpr f32 WIDGET_SIDES_MAX_RATIO = 0.70f;

		inline static editor_settings_t& get()
		{
			static editor_settings_t instance = {};

			return instance;
		}

		bool save();
		bool save_with_project(const editor_project_settings_data_t& project_settings, const editor_settings_configurable_t& editor_settings) const;
		void record_recent_project(const char* path);
		void remove_recent_project(const char* path);

		editor_import_settings_t					  import						= {};
		nlohmann::json								  import_options				= nlohmann::json::object();
		hash_map_t<sid_t, editor_panel_window_size_t> panel_window_sizes			= {};
		editor_project_cook_options_t				  project_cook					= {};
		vector_t<editor_recent_project_t>			  recent_projects				= {};
		string_t									  last_project_path				= "";
		editor_settings_configurable_t				  configurable					= {};
		f32											  widget_editor_hierarchy_ratio = 0.20f;
		f32											  widget_editor_inspector_ratio = 0.28f;
		u8											  texture_preview_channel_mask	= 0x0Fu;
	};

	BRC_DEFINE_TYPE_ID(editor_settings_configurable_t);

	struct editor_settings_reflection_t
	{
		editor_settings_reflection_t();
	};

	BRC_EDITOR_API void to_json(nlohmann::json& j, const editor_import_settings_t& settings);
	BRC_EDITOR_API void from_json(const nlohmann::json& j, editor_import_settings_t& settings);
	BRC_EDITOR_API void to_json(nlohmann::json& j, const editor_panel_window_size_t& size);
	BRC_EDITOR_API void from_json(const nlohmann::json& j, editor_panel_window_size_t& size);
	BRC_EDITOR_API void to_json(nlohmann::json& j, const editor_recent_project_t& project);
	BRC_EDITOR_API void from_json(const nlohmann::json& j, editor_recent_project_t& project);
	BRC_EDITOR_API void to_json(nlohmann::json& j, const editor_settings_t& settings);
	BRC_EDITOR_API void from_json(const nlohmann::json& j, editor_settings_t& settings);
}
