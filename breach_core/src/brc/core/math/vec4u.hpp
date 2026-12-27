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
#include "core/common/type_id.hpp"

namespace brc
{
	/// <summary>4D 32-bit unsigned integer vector.</summary>
	struct BRC_API vec4u_t
	{
		static vec4u_t zero;
		static vec4u_t one;

		u32 x;
		u32 y;
		u32 z;
		u32 w;
	};

	BRC_DEFINE_TYPE_ID(vec4u_t);

	/// <summary>[Engine Internal] Static reflection registrar for <see cref="vec4u_t"/>.</summary>
	struct vec4u_reflection_t
	{
		vec4u_reflection_t();
	};

}
