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

#include <brc/core/memory/chunk_handle.hpp>

namespace brc
{
	class editor_panel_skeleton_viewer_t;

	struct editor_command_skeleton_edit_payload_t
	{
		chunk_handle32_t previous_stream = {};
		chunk_handle32_t post_stream	 = {};
		u32				 previous_joint	 = UINT32_MAX;
		u32				 previous_slot	 = UINT32_MAX;
		u32				 post_joint		 = UINT32_MAX;
		u32				 post_slot		 = UINT32_MAX;
	};

	class BRC_EDITOR_API editor_command_skeleton_edit_t final
	{
	public:
		editor_command_skeleton_edit_t()												 = delete;
		~editor_command_skeleton_edit_t()												 = delete;
		editor_command_skeleton_edit_t(const editor_command_skeleton_edit_t&)			 = delete;
		editor_command_skeleton_edit_t& operator=(const editor_command_skeleton_edit_t&) = delete;

		// -----------------------------------------------------------------------------
		// impl
		// -----------------------------------------------------------------------------

		static bool begin(editor_panel_skeleton_viewer_t& viewer);
		static bool submit(editor_panel_skeleton_viewer_t& viewer, const char* debug_name, bool notify);
		static void cancel(editor_panel_skeleton_viewer_t& viewer);
	};
}
