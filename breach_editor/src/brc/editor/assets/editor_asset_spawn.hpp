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
#include <brc/core/data/span.hpp>
#include <brc/core/runtime/world/ecs_defs.hpp>

namespace brc
{
	struct editor_payload_t;
	struct editor_placement_t;

	struct editor_asset_spawn_desc_t
	{
		const editor_payload_t*	  payload			   = nullptr;
		const editor_placement_t* placement			   = nullptr;
		editor_world_handle_t	  world				   = {};
		entity_id_t				  parent			   = NULL_ENTITY_ID;
		entity_id_t				  target_entity		   = NULL_ENTITY_ID;
		u8						  target_material_slot = 0;
	};

	class BRC_EDITOR_API editor_asset_spawn_t final
	{
	public:
		editor_asset_spawn_t()										 = delete;
		~editor_asset_spawn_t()										 = delete;
		editor_asset_spawn_t(const editor_asset_spawn_t&)			 = delete;
		editor_asset_spawn_t& operator=(const editor_asset_spawn_t&) = delete;

		static bool spawn_from_payload(const editor_asset_spawn_desc_t& desc);
		static bool spawn_from_assets(span_t<const sid_t> asset_guids, const editor_asset_spawn_desc_t& desc);
		static bool is_material_payload(const editor_payload_t& payload);
		static bool resolve_material_assignment_slot(editor_world_handle_t world, entity_id_t target_entity, u8 requested_slot, u8& out_slot, bool& out_uses_slot);
	};
}
