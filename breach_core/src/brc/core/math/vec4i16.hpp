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
	class ostream_t;
	class istream_t;

	/// <summary>4D 16-bit signed integer vector.</summary>
	struct BRC_API vec4i16_t
	{
		/// <summary>Writes <c>x, y, z, w</c> to <paramref name="stream"/>.</summary>
		void serialize(ostream_t& stream) const;

		/// <summary>Reads <c>x, y, z, w</c> from <paramref name="stream"/>.</summary>
		void deserialize(istream_t& stream);

		static vec4i16_t zero;
		static vec4i16_t one;

		vec4i16_t operator-(const vec4i16_t& other) const
		{
			return {static_cast<i16>(x - other.x), static_cast<i16>(y - other.y), static_cast<i16>(z - other.z), static_cast<i16>(w - other.w)};
		}

		vec4i16_t operator+(const vec4i16_t& other) const
		{
			return {static_cast<i16>(x + other.x), static_cast<i16>(y + other.y), static_cast<i16>(z + other.z), static_cast<i16>(w + other.w)};
		}

		i16 x;
		i16 y;
		i16 z;
		i16 w;
	};

}
