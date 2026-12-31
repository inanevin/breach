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

#include "core/input/input_mappings.hpp"

namespace brc::window_util
{
	/// <summary>[Engine Internal] Native input codes in the button order used by gameplay and UI.</summary>
	inline constexpr input_code_e MOUSE_BUTTONS[] = {
		input_code_e::mouse_0,
		input_code_e::mouse_1,
		input_code_e::mouse_2,
		input_code_e::mouse_3,
		input_code_e::mouse_4,
		input_code_e::mouse_5,
		input_code_e::mouse_6,
		input_code_e::mouse_7,
	};

	inline constexpr u8 MOUSE_BUTTON_COUNT = sizeof(MOUSE_BUTTONS) / sizeof(MOUSE_BUTTONS[0]);

	/// <summary>[Engine Internal] Returns the zero-based button index or MOUSE_BUTTON_COUNT for an unknown code.</summary>
	inline constexpr u8 get_mouse_button_index(u16 code)
	{
		for (u8 i = 0; i < MOUSE_BUTTON_COUNT; ++i)
		{
			if (static_cast<u16>(MOUSE_BUTTONS[i]) == code)
				return i;
		}

		return MOUSE_BUTTON_COUNT;
	}
}
