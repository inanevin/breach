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

#include "packing.hpp"

#include <meshoptimizer.h>

namespace brc
{
	u32 packing_t::pack_direction_10_10_10_2(f32 x, f32 y, f32 z, f32 sign)
	{
		const u32 packed_x	  = static_cast<u32>(meshopt_quantizeUnorm(x * 0.5f + 0.5f, 10));
		const u32 packed_y	  = static_cast<u32>(meshopt_quantizeUnorm(y * 0.5f + 0.5f, 10));
		const u32 packed_z	  = static_cast<u32>(meshopt_quantizeUnorm(z * 0.5f + 0.5f, 10));
		const u32 packed_sign = sign < 0.0f ? 0u : 3u;
		return packed_x | (packed_y << 10) | (packed_z << 20) | (packed_sign << 30);
	}
}
