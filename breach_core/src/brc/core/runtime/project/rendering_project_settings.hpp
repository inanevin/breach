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

#include "core/common/size_definitions.hpp"

namespace brc
{
	/// <summary>Resolution scale factor used for screen-space Brixelizer global illumination tracing.</summary>
	enum class gi_resolution_e : u8
	{
		native,
		three_quarter,
		half,
		quarter,
		count,
	};

	/// <summary>Project-wide FidelityFX Brixelizer global illumination voxel-cascade and memory settings.</summary>
	struct brixelizer_gi_settings_t
	{
		static inline constexpr u8 MAX_CASCADES = 8;

		/// <summary>Voxel edge length in world units at the finest cascade (doubles at each subsequent cascade level).</summary>
		f32				voxel_size				= 0.125f;
		u32				max_bricks_per_bake		= 4096;
		u32				max_triangle_references = 4u << 20;
		u32				triangle_swap_size_mb	= 32;
		gi_resolution_e resolution				= gi_resolution_e::half;
		u8				cascade_count			= 6;

		bool operator==(const brixelizer_gi_settings_t& other) const = default;
	};

	/// <summary>Hard upper limit on simultaneous realtime shadow views allocated by the engine.</summary>
#define ENGINE_SHADOW_VIEW_MAX 64

	/// <summary>Project-wide budgets, resolution bounds, and culling distances for realtime local-light shadows.</summary>
	struct engine_shadow_settings_t
	{
		/// <summary>Camera distance (world units) beyond which point, spot, and area light shadows are culled.</summary>
		f32 shadow_distance = 200.0f;

		/// <summary>Distance (world units) over which realtime shadows smoothly fade out.</summary>
		f32 shadow_fade_distance = 30.0f;

		/// <summary>VRAM budget in megabytes (1 MB = 1024 x 1024 bytes; each depth texel uses 4 bytes) for visible realtime shadow views.</summary>
		u32 memory_budget_mb = 64;

		u16 min_resolution = 256;
		u16 max_resolution = 2048;
		u16 max_views	   = 48;

		bool operator==(const engine_shadow_settings_t&) const = default;
	};

	/// <summary>Top-level project rendering settings container.</summary>
	struct rendering_project_settings_t
	{
		brixelizer_gi_settings_t gi		 = {};
		engine_shadow_settings_t shadows = {};

		bool operator==(const rendering_project_settings_t& other) const = default;
	};
}
