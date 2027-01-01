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
#include "core/runtime/world/ecs_defs.hpp"

namespace brc
{
	class world_t;
	struct gameplay_project_settings_t;

	/// <summary>[Engine Internal] Fixed world steps and elapsed frame time accepted for the current update.</summary>
	struct world_tick_timing_t
	{
		i64 fixed_us			= 0;
		f32 step_seconds		= 0.0f;
		f32 frame_delta_seconds = 0.0f;
		u32 steps				= 0;
	};

	/// <summary>
	/// Static helper queries and per-tick synchronization routines operating on a <see cref="world_t"/>.
	/// </summary>
	class BRC_API world_util_t final
	{
	public:
#pragma region lifetime

		world_util_t() = delete;

#pragma endregion

#pragma region impl

		/// <summary>[Engine Internal] Treats long gaps as pauses and retains only the fractional step in <paramref name="accumulator_us"/> after applying the step budget.</summary>
		static world_tick_timing_t calculate_tick_timing(const gameplay_project_settings_t& settings, i64 delta_us, i64& accumulator_us);

		/// <summary>Acquires missing component resources and releases unused ones on the main thread. Call once after adding, editing or removing resource-bearing components, including entity deletion.</summary>
		/// <param name="edited_component">When supplied, skip the scan if this component has no resource fields.</param>
		static void sync_resources(world_t& world, sid_t edited_component = NULL_SID);

		/// <summary>[Engine Internal] Advances <see cref="component_destroyer_t"/> countdowns and destroys expired entities.</summary>
		static void sync_destroyers(world_t& world, f32 dt);

		/// <summary>[Engine Internal] Synchronizes runtime sprite renderer data with <see cref="component_sprite_renderer_t"/> state.</summary>
		static void sync_sprite_renderers(world_t& world);

		/// <summary>[Engine Internal] Updates reflection probe capture schedules and dirty flags for the current tick.</summary>
		static void sync_reflection_probes(world_t& world, u64 tick_count);

		/// <summary>[Engine Internal] Recomputes world-space <see cref="component_system_aabb_t"/> bounds for renderable entities.</summary>
		static void sync_aabbs(world_t& world);

#pragma endregion
	};
}
