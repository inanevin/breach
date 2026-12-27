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
#include <brc/core/data/span.hpp>
#include <brc/core/memory/chunk_allocator.hpp>
#include <brc/core/runtime/resources/material_def.hpp>

namespace brc
{
	struct editor_command_material_edit_payload_t
	{
		chunk_handle32_t material_ids		= {};
		chunk_handle32_t previous_materials = {};
		chunk_handle32_t post_materials		= {};
		u32				 count				= 0;
	};

	class BRC_EDITOR_API editor_command_material_edit_t final
	{
	public:
		editor_command_material_edit_t() = delete;

		static bool edit(span_t<const sid_t> materials, span_t<const material_def_t> previous, span_t<const material_def_t> post);
	};

	class BRC_EDITOR_API editor_command_shader_edit_t final
	{
	public:
		editor_command_shader_edit_t() = delete;

		static bool edit(span_t<const sid_t> materials, span_t<const material_def_t> previous, span_t<const resource_handle_t> post_shaders);
	};
}
