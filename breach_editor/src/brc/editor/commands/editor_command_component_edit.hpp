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
#include <brc/core/memory/chunk_handle.hpp>
#include <brc/core/runtime/world/ecs_defs.hpp>

namespace brc
{
	class ostream_t;

	struct editor_command_component_edit_payload_t
	{
		chunk_handle32_t	  previous_streams = {};
		chunk_handle32_t	  post_streams	   = {};
		chunk_handle32_t	  entity_guids	   = {};
		editor_world_handle_t world			   = {};
		sid_t				  component_type   = 0;
		u32					  count			   = 0;
	};

	class BRC_EDITOR_API editor_command_component_edit_t final
	{
	public:
		editor_command_component_edit_t() = delete;

		static bool edit(editor_world_handle_t world, span_t<const entity_id_t> entities, sid_t component_type, span_t<const ostream_t> previous_streams, span_t<const ostream_t> post_streams);
	};
}
