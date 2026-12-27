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

#include "core/common/size_definitions.hpp"

namespace brc
{
	/// <summary>[Engine Internal] Backend descriptor heap allocation pairing CPU/GPU descriptor addresses with its base slot index and count.</summary>
	struct descriptor_handle_t
	{
		size_t cpu	 = 0;
		u64	   gpu	 = 0;
		u32	   index = 0;
		u32	   count = 0;

		bool operator==(const descriptor_handle_t& other) const
		{
			return cpu == other.cpu && gpu == other.gpu;
		}
	};

}
