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
#include "editor/commands/editor_command_snapshot.hpp"
#include "editor/world/editor_world_handle.hpp"
#include <brc/core/data/span.hpp>
#include <brc/core/runtime/world/ecs_defs.hpp>

#include <brc/core/common/size_definitions.hpp>

namespace brc
{
	struct sequence_def_t;

	struct editor_sequence_binding_t
	{
		entity_guid_t player   = NULL_ENTITY_GUID;
		sid_t		  slot	   = NULL_SID;
		entity_guid_t target   = NULL_ENTITY_GUID;
		entity_guid_t previous = NULL_ENTITY_GUID;
	};

	struct editor_command_sequence_edit_payload_t
	{
		sid_t									  sequence_id	= NULL_SID;
		chunk_handle32_t						  bindings		= {};
		u32										  binding_count = 0;
		editor_command_snapshot_t<sequence_def_t> definitions	= {};
	};

	class BRC_EDITOR_API editor_command_sequence_edit_t final
	{
	public:
		editor_command_sequence_edit_t() = delete;

		static bool edit(sid_t sequence_id, const sequence_def_t& previous, const sequence_def_t& post, const char* debug_name = "Sequence Edit", editor_world_handle_t world = {}, span_t<const editor_sequence_binding_t> bindings = {});
	};
}
