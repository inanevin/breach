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

namespace brc
{
	/// <summary>[Engine Internal] Process-wide FreeType library lifecycle wrapper managed by <see cref="engine_runtime_t"/>.</summary>
	class BRC_API freetype_runtime_t
	{
	public:
		/// <summary>[Engine Internal] Initializes the FreeType library instance and default LCD filter. Asserts not already initialized.</summary>
		static bool init();

		/// <summary>[Engine Internal] Releases the FreeType library instance. Asserts currently initialized.</summary>
		static void uninit();

		/// <summary>[Engine Internal] Returns the opaque <c>FT_Library</c> handle. Asserts currently initialized.</summary>
		static void* get_library();

	private:
		static void* s_library;
	};
}
