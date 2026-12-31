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
#include <brc/core/runtime/world/ecs_defs.hpp>

namespace brc
{
	class editor_world_t;
	class world_t;

	class BRC_EDITOR_API editor_asset_creator_t final
	{
	public:
		editor_asset_creator_t()										 = delete;
		~editor_asset_creator_t()										 = delete;
		editor_asset_creator_t(const editor_asset_creator_t&)			 = delete;
		editor_asset_creator_t& operator=(const editor_asset_creator_t&) = delete;

		static bool on_create_menu(sid_t descriptor, sid_t item_id, sid_t parent_folder_guid, const char* name, sid_t* out_guid, void* user_data);
		static bool create_prefab_from_entity(world_t& world, entity_id_t entity, sid_t parent_folder_guid, const char* name = nullptr, bool allow_overwrite = false, sid_t* out_guid = nullptr);
		static bool create_world_asset(editor_world_t& editor_world, sid_t parent_folder_guid, const char* name, sid_t existing_guid = NULL_SID, bool allow_overwrite = true, sid_t* out_guid = nullptr);
		static bool create_ragdoll_from_skeleton(sid_t skeleton_guid, sid_t* out_guid = nullptr);
	};
}
