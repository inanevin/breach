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

#include "editor/world/editor_world_handle.hpp"
#include <brc/core/data/frame_vector.hpp>
#include <brc/core/data/span.hpp>
#include <brc/core/math/quat.hpp>
#include <brc/core/memory/chunk_handle.hpp>
#include <brc/core/runtime/world/ecs_defs.hpp>

namespace brc
{
	class world_t;

#define EDITOR_ENTITY_INFO_NAME_SIZE 256

	struct editor_entity_info_data_t
	{
		char	name[EDITOR_ENTITY_INFO_NAME_SIZE] = {};
		vec3f_t pos								   = vec3f_t::zero;
		quat_t	rot								   = {};
		vec3f_t scale							   = vec3f_t::one;
	};

	struct editor_command_paste_entity_info_payload_t
	{
		chunk_handle32_t		  old_infos	   = {};
		chunk_handle32_t		  entity_guids = {};
		editor_entity_info_data_t info		   = {};
		editor_world_handle_t	  world		   = {};
		u32						  count		   = 0;
	};

	struct editor_command_edit_entity_info_payload_t
	{
		chunk_handle32_t	  previous_infos = {};
		chunk_handle32_t	  post_infos	 = {};
		chunk_handle32_t	  entity_guids	 = {};
		editor_world_handle_t world			 = {};
		u32					  count			 = 0;
	};

	class BRC_EDITOR_API editor_commands_entity_info_t final
	{
	public:
		editor_commands_entity_info_t() = delete;

		static editor_entity_info_data_t read(world_t& world, entity_id_t entity);
		static void						 apply(world_t& world, entity_id_t entity, const editor_entity_info_data_t& info);
		static bool						 paste(editor_world_handle_t world, entity_id_t entity, const editor_entity_info_data_t& info);
		static bool						 paste(editor_world_handle_t world, const frame_vector_t<entity_id_t>& entities, const editor_entity_info_data_t& info);
		static bool						 edit(editor_world_handle_t world, span_t<const entity_id_t> entities, span_t<const editor_entity_info_data_t> previous_infos, span_t<const editor_entity_info_data_t> post_infos, bool apply_and_notify = false);
	};
}
