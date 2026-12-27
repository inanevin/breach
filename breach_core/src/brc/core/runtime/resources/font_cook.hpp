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

#include "core/common/type_id.hpp"

#include "core/runtime/resources/font.hpp"

namespace brc
{
	class ostream_t;
	struct resource_header_t;

	/// <summary>
	/// Asset cooking configuration for font resources.
	/// </summary>
	struct BRC_API font_cook_config_t
	{
		u32 reserved = 0;
	};

	/// <summary>
	/// Cooks TrueType/OpenType font files into engine binary font resources.
	/// </summary>
	class BRC_API font_cooker_t final
	{
	public:
		font_cooker_t() = delete;

		/// <summary>Cooks the font file at <paramref name="full_path"/> using <paramref name="cfg"/> into <paramref name="out_header"/> and <paramref name="stream"/>.</summary>
		static bool cook_from_file(const font_cook_config_t& cfg, const char* full_path, resource_header_t& out_header, ostream_t& stream);
	};

	BRC_DEFINE_TYPE_ID(font_cook_config_t);

	/// <summary>[Engine Internal] Static reflection registrar for <see cref="font_cook_config_t"/>.</summary>
	struct font_cook_config_reflection_t
	{
		font_cook_config_reflection_t();
	};

}
