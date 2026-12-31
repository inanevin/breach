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
#include "core/gfx/common/descriptions.hpp"
#include "core/gfx/common/shader_description.hpp"

namespace brc
{
	/// <summary>Slots for inline 32-bit root constants exposed by the engine's global bindless layout.</summary>
	enum gpu_constant_e : u8
	{
		constant_global0 = 0,
		constant_rp0,
		constant_rp1,
		constant_rp2,
		constant_rp3,
		constant_rp4,
		constant_rp5,
		constant_rp6,
		constant_max,
	};

	/// <summary>Describes an immutable static sampler entry in the engine's global bindless layout.</summary>
	struct global_static_sampler_binding_t
	{
		sampler_desc_t desc		  = {};
		u32			   set		  = 0;
		u32			   binding	  = 0;
		shader_stage_e visibility = shader_stage_e::fragment;
	};

	/// <summary>Factory helpers for creating the global bindless root layout and standard sampler descriptors.</summary>
	class BRC_API gfx_util_t
	{
	public:
		static constexpr u8 GLOBAL_STATIC_SAMPLER_MAX = 8;

		/// <summary>
		/// Creates and finalizes the engine's standard bindless root layout containing <c>constant_max</c> root constants and immutable samplers (linear, nearest, nearest-repeat, plus 2D/cube shadow comparison samplers for graphics layouts).
		/// Caller owns the returned handle and must destroy it via <c>gfx_backend_t::destroy_bind_layout</c>.
		/// </summary>
		static gfx_handle_t create_bind_layout_global(bool is_compute);

		/// <summary>
		/// Populates <paramref name="out_samplers"/> with the canonical immutable static samplers for the global bindless layout and returns the entry count.
		/// Shared by both runtime bind-layout creation and shader compilation backends (e.g., Metal IR root-signature generation) so static sampler bindings cannot drift.
		/// </summary>
		static u8 get_global_static_samplers(bool is_compute, global_static_sampler_binding_t out_samplers[GLOBAL_STATIC_SAMPLER_MAX]);

		/// <summary>Returns a clamped trilinear sampler descriptor (LOD 0..16).</summary>
		static sampler_desc_t get_sampler_desc_linear();

		/// <summary>Returns a clamped point/nearest sampler descriptor (LOD 0..16).</summary>
		static sampler_desc_t get_sampler_desc_nearest();

		/// <summary>Returns a repeating point/nearest sampler descriptor (LOD 0..16).</summary>
		static sampler_desc_t get_sampler_desc_nearest_repeat();

		/// <summary>Returns a clamped linear comparison sampler (<c>compare_op_e::lequal</c>, white border) for 2D shadow maps.</summary>
		static sampler_desc_t get_sampler_desc_shadow_2d();

		/// <summary>Returns a clamped linear comparison sampler (<c>compare_op_e::lequal</c>, white border) for cubemap shadow maps.</summary>
		static sampler_desc_t get_sampler_desc_shadow_cube();
	};
}
