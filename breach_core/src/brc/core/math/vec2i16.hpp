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

#include "core/common/brc_exports.hpp"
#include "core/common/size_definitions.hpp"

namespace brc
{
	/// <summary>2D 16-bit signed integer vector (commonly used for screen/window pixel positions).</summary>
	struct BRC_API vec2i16_t
	{
		static vec2i16_t zero;
		static vec2i16_t one;

		/// <summary>Clamps each component of <paramref name="v"/> independently between <paramref name="min"/> and <paramref name="max"/>.</summary>
		static vec2i16_t clamp(const vec2i16_t& v, const vec2i16_t& min, const vec2i16_t& max);

		vec2i16_t operator-(const vec2i16_t& other) const
		{
			return {static_cast<i16>(x - other.x), static_cast<i16>(y - other.y)};
		}

		vec2i16_t operator+(const vec2i16_t& other) const
		{
			return {static_cast<i16>(x + other.x), static_cast<i16>(y + other.y)};
		}

		bool operator==(const vec2i16_t& other) const
		{
			return x == other.x && y == other.y;
		}

		i16 x;
		i16 y;
	};

}
