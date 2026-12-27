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

#include <brc/core/common/type_id.hpp>
#include <brc/core/data/string.hpp>
#include <brc/core/runtime/resources/texture_compression.hpp>

namespace brc
{
	struct editor_asset_import_callbacks_t;
	struct editor_asset_import_context_t;

	enum class glb_axis_e : u8
	{
		positive_x,
		negative_x,
		positive_y,
		negative_y,
		positive_z,
		negative_z,
	};

	struct BRC_EDITOR_API glb_cook_config_t
	{
		texture_compression_e texture_compression	 = texture_compression_e::block;
		glb_axis_e			  source_up_axis		 = glb_axis_e::positive_y;
		glb_axis_e			  source_forward_axis	 = glb_axis_e::positive_z;
		bool				  import_textures		 = true;
		bool				  import_materials		 = true;
		bool				  force_double_sided_off = true;
		bool				  import_animations		 = true;
		bool				  import_collisions		 = true;
		bool				  import_lights			 = true;
		bool				  combine_meshes		 = false;
		bool				  optimize_mesh			 = true;
		bool				  generate_mipmaps		 = false;

		bool is_basis_valid() const;
	};

	class BRC_EDITOR_API editor_glb_importer_t final
	{
	public:
		editor_glb_importer_t()										   = delete;
		~editor_glb_importer_t()									   = delete;
		editor_glb_importer_t(const editor_glb_importer_t&)			   = delete;
		editor_glb_importer_t& operator=(const editor_glb_importer_t&) = delete;

		static bool validate_import_options(const void* options, string_t& out_error_title, string_t& out_error_message, void* user_data);
		static bool custom_import(const editor_asset_import_context_t& context);
		static bool import_glb(const string_t& assets_path, const char* target_directory, const char* source_full_path, const char* default_lit_shader_source_path, const glb_cook_config_t& cook_config, const editor_asset_import_callbacks_t& callbacks);
	};

	BRC_DEFINE_TYPE_ID(glb_axis_e);
	BRC_DEFINE_TYPE_ID(glb_cook_config_t);

	struct glb_axis_reflection_t
	{
		glb_axis_reflection_t();
	};

	struct glb_cook_config_reflection_t
	{
		glb_cook_config_reflection_t();
	};
}
