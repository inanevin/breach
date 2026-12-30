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

#include <brc/core/input/input_mappings.hpp>
#include <brc/core/platform/process.hpp>

#ifdef BRC_PLATFORM_OSX
#define BRC_EDITOR_PRIMARY_MOD_LABEL			"Cmd"
#define BRC_EDITOR_SHORTCUT(key)				"Cmd+" key
#define BRC_EDITOR_REDO_SHORTCUT				"Cmd+Shift+Z"
#define BRC_EDITOR_EXIT_SHORTCUT				"Cmd+Q"
#define BRC_EDITOR_REVEAL_IN_FILE_MANAGER_LABEL "Reveal in Finder"
#else
#define BRC_EDITOR_PRIMARY_MOD_LABEL			"Ctrl"
#define BRC_EDITOR_SHORTCUT(key)				"Ctrl+" key
#define BRC_EDITOR_REDO_SHORTCUT				"Ctrl+Y"
#define BRC_EDITOR_EXIT_SHORTCUT				"Alt+F4"
#define BRC_EDITOR_REVEAL_IN_FILE_MANAGER_LABEL "Show in Explorer"
#endif

namespace brc
{
	class editor_input_util_t final
	{
	public:
		editor_input_util_t()									   = delete;
		~editor_input_util_t()									   = delete;
		editor_input_util_t(const editor_input_util_t&)			   = delete;
		editor_input_util_t& operator=(const editor_input_util_t&) = delete;

		static inline bool is_primary_modifier_down()
		{
#ifdef BRC_PLATFORM_OSX
			return process_t::is_key_down(input_code_e::key_lgui) || process_t::is_key_down(input_code_e::key_rgui);
#else
			return process_t::is_key_down(input_code_e::key_lctrl) || process_t::is_key_down(input_code_e::key_rctrl);
#endif
		}

		static inline bool is_shift_down()
		{
			return process_t::is_key_down(input_code_e::key_lshift) || process_t::is_key_down(input_code_e::key_rshift);
		}
	};
}
