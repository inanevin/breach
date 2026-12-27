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

namespace brc
{
	class editor_command_system_t;
	class editor_panel_animation_library_t;
	struct animation_library_def_t;

	class BRC_EDITOR_API editor_command_animation_library_edit_t final
	{
	public:
		editor_command_animation_library_edit_t()																 = delete;
		~editor_command_animation_library_edit_t()																 = delete;
		editor_command_animation_library_edit_t(const editor_command_animation_library_edit_t& other)			 = delete;
		editor_command_animation_library_edit_t& operator=(const editor_command_animation_library_edit_t& other) = delete;

		// -----------------------------------------------------------------------------
		// impl
		// -----------------------------------------------------------------------------

		static bool begin(editor_panel_animation_library_t& panel);
		static bool submit(editor_panel_animation_library_t& panel, const char* debug_name);
		static void cancel(editor_panel_animation_library_t& panel);
		static bool select(editor_panel_animation_library_t& panel, u32 selected_layer, u32 selected_state = UINT32_MAX, u32 selected_clip = UINT32_MAX);
	};
}
