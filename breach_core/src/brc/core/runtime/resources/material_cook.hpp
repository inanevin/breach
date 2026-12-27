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
	struct material_def_t;
	class ostream_t;
	struct resource_header_t;

	/// <summary>
	/// Cooks an authored <see cref="material_def_t"/> into a binary material resource and computes source-dependency fingerprints.
	/// </summary>
	class BRC_API material_cooker_t final
	{
	public:
		material_cooker_t() = delete;

		/// <summary>Cooks <paramref name="def"/> into <paramref name="out_header"/> and binary payload <paramref name="stream"/>.</summary>
		static bool cook_from_def(const material_def_t& def, resource_header_t& out_header, ostream_t& stream);

		/// <summary>Computes a combined change-detection timestamp/fingerprint across <paramref name="def"/> and its referenced shader.</summary>
		static bool collect_source_tick(const material_def_t& def, u64& out);
	};
}
