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

#include "core/runtime/resources/common_resources.hpp"

namespace brc
{
	/// <summary>
	/// Runtime physics surface properties for a loaded <see cref="resource_type_e::physical_material"/> asset.
	/// </summary>
	struct physical_material_runtime_t
	{
		f32 restitution		= 0.0f;
		f32 friction		= 0.2f;
		f32 angular_damping = 0.05f;
		f32 linear_damping	= 0.05f;
	};

	/// <summary>
	/// [Engine Internal] Reserved loader internals struct for physical material resources.
	/// </summary>
	struct physical_material_internals_t
	{
		u32 reserved = 0;
	};

	/// <summary>
	/// [Engine Internal] Loader callbacks for <see cref="resource_type_e::physical_material"/> assets.
	/// </summary>
	class BRC_API physical_material_loader_t final
	{
	public:
		physical_material_loader_t() = delete;

		static constexpr u32 WIRE_MAGIC	  = make_resource_wire_magic('P', 'M', 'A', 'T');
		static constexpr u32 WIRE_VERSION = 0;

		/// <summary>[Engine Internal] Loads a cooked physical material payload from <paramref name="rfs"/>.</summary>
		static bool load(resource_entry_t& entry, resource_context_t& ctx, resource_file_system_t& rfs, size_t payload_offset);

		/// <summary>[Engine Internal] Unloads a physical material resource entry.</summary>
		static void unload(resource_entry_t& entry, resource_context_t& ctx);
	};

	/// <summary>[Engine Internal] Static <see cref="resource_type_desc_t"/> descriptor for physical material resources.</summary>
	extern BRC_API const resource_type_desc_t physical_material_resource_desc;
}
