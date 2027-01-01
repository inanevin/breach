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
#include "core/data/string.hpp"
#include "core/data/vector.hpp"
#include "core/runtime/physics/physics_project_settings.hpp"
#include "core/runtime/project/rendering_project_settings.hpp"

namespace brc
{
	/// <summary>Project-wide simulation timing and entity tag definitions.</summary>
	struct gameplay_project_settings_t
	{
		vector_t<string_t> tags = {};

		/// <summary>Fixed gameplay logic tick rate in Hz (clamped to [15, 240] by <see cref="project_settings_t::normalize"/>).</summary>
		u32 world_tick_rate = 60;

		/// <summary>Fixed physics simulation rate in Hz (clamped to [30, 240] by <see cref="project_settings_t::normalize"/>).</summary>
		u32 world_physics_rate = 60;

		/// <summary>Maximum fixed simulation substeps executed per main loop iteration (clamped to [1, 8] by <see cref="project_settings_t::normalize"/>).</summary>
		u32 max_sim_steps = 4;

		/// <summary>Frame gaps at or above this duration in milliseconds count as pauses and contribute no simulation time.</summary>
		u32 pause_threshold_ms = 250;

		bool operator==(const gameplay_project_settings_t&) const = default;
	};

	/// <summary>Reflected project-wide configuration for gameplay, physics and rendering.</summary>
	struct BRC_API project_settings_t
	{
		physics_project_settings_t	 physics   = {};
		gameplay_project_settings_t	 gameplay  = {};
		rendering_project_settings_t rendering = {};

		/// <summary>Clamps all fields to valid runtime ranges and normalizes nested physics settings (using <paramref name="previous"/> to preserve layer-matrix edits when provided).</summary>
		void normalize(const project_settings_t* previous = nullptr);

		bool operator==(const project_settings_t&) const = default;
	};

	BRC_DEFINE_TYPE_ID(engine_shadow_settings_t);
	BRC_DEFINE_TYPE_ID(gi_resolution_e);
	BRC_DEFINE_TYPE_ID(brixelizer_gi_settings_t);
	BRC_DEFINE_TYPE_ID(rendering_project_settings_t);
	BRC_DEFINE_TYPE_ID(gameplay_project_settings_t);
	BRC_DEFINE_TYPE_ID(project_settings_t);

	/// <summary>[Engine Internal] Static reflection registrar for project settings types.</summary>
	struct project_settings_reflection_t
	{
		project_settings_reflection_t();
	};

}
