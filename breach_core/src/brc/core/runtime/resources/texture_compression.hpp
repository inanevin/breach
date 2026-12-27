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

#include "core/common/type_id.hpp"

#include "core/common/size_definitions.hpp"

namespace brc
{
	/// <summary>
	/// Compression encoding stored in a cooked 2D texture asset.
	/// </summary>
	enum class texture_compression_e : u8
	{
		uncompressed,
		png,
		block,
	};

	BRC_DEFINE_TYPE_ID(texture_compression_e);

	/// <summary>[Engine Internal] Static reflection registrar for <see cref="texture_compression_e"/>.</summary>
	struct texture_compression_reflection_t
	{
		texture_compression_reflection_t();
	};
}
