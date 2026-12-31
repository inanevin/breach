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

#include "process.hpp"
#include "common_window.hpp"
#include "core/io/assert.hpp"

namespace brc
{
	const monitor_info_t& process_t::find_primary_monitor(const vector_t<monitor_info_t>& monitors)
	{
		BRC_ASSERT(!monitors.empty());

		for (const monitor_info_t& monitor : monitors)
		{
			if (monitor.is_primary)
				return monitor;
		}

		return monitors[0];
	}

	u16 process_t::get_character_mask_from_key(u32 key, char ch)
	{
		if (ch < ' ' || ch > '~')
			return static_cast<u16>(character_mask_e::control);

		u16 mask = static_cast<u16>(character_mask_e::printable);

		if (ch == ' ')
			mask |= static_cast<u16>(character_mask_e::whitespace);
		else if (ch >= '0' && ch <= '9')
			mask |= static_cast<u16>(character_mask_e::number);
		else if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z'))
			mask |= static_cast<u16>(character_mask_e::letter);
		else
		{
			mask |= static_cast<u16>(character_mask_e::symbol);

			if (ch == '.' || ch == ',')
				mask |= static_cast<u16>(character_mask_e::separator);

			if (ch == '-' || ch == '+' || ch == '*' || ch == '/')
				mask |= static_cast<u16>(character_mask_e::op);

			if (ch == '-' || ch == '+')
				mask |= static_cast<u16>(character_mask_e::sign);
		}

		return mask;
	}
}
