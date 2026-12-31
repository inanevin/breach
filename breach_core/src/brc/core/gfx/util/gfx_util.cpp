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

#include "core/gfx/util/gfx_util.hpp"
#include "core/math/vec4f.hpp"
#include "core/gfx/backend/backend.hpp"
#include "core/gfx/common/descriptions.hpp"

namespace brc
{
	u8 gfx_util_t::get_global_static_samplers(bool is_compute, global_static_sampler_binding_t out_samplers[GLOBAL_STATIC_SAMPLER_MAX])
	{
		const shader_stage_e stg   = is_compute ? shader_stage_e::compute : shader_stage_e::fragment;
		u8					 count = 0;

		out_samplers[count++] = {.desc = gfx_util_t::get_sampler_desc_linear(), .set = 0, .binding = 0, .visibility = stg};
		out_samplers[count++] = {.desc = gfx_util_t::get_sampler_desc_nearest(), .set = 0, .binding = 1, .visibility = stg};
		out_samplers[count++] = {.desc = gfx_util_t::get_sampler_desc_nearest_repeat(), .set = 0, .binding = 2, .visibility = stg};

		if (!is_compute)
		{
			out_samplers[count++] = {.desc = gfx_util_t::get_sampler_desc_shadow_2d(), .set = 0, .binding = 3, .visibility = stg};
			out_samplers[count++] = {.desc = gfx_util_t::get_sampler_desc_shadow_cube(), .set = 0, .binding = 4, .visibility = stg};
		}

		return count;
	}

	gfx_handle_t gfx_util_t::create_bind_layout_global(bool is_compute)
	{
		gfx_backend_t& backend = gfx_backend_t::get();

		gfx_handle_t layout = backend.create_empty_bind_layout();

		backend.bind_layout_add_constant(layout, constant_max, 0, 0, shader_stage_e::all);

		global_static_sampler_binding_t samplers[GLOBAL_STATIC_SAMPLER_MAX] = {};
		const u8						sampler_count						= gfx_util_t::get_global_static_samplers(is_compute, samplers);

		for (u8 i = 0; i < sampler_count; ++i)
			backend.bind_layout_add_immutable_sampler(layout, samplers[i].set, samplers[i].binding, samplers[i].desc, samplers[i].visibility);

		backend.finalize_bind_layout(layout, is_compute, true, "global_layout");

		return layout;
	}

	sampler_desc_t gfx_util_t::get_sampler_desc_linear()
	{
		return {
			.anisotropy = 0,
			.min_lod	= 0.0f,
			.max_lod	= 16.0f,
			.lod_bias	= 0.0f,
			.address_u	= address_mode_e::clamp,
			.address_v	= address_mode_e::clamp,
			.min_filter = sampler_filter_e::linear,
			.mag_filter = sampler_filter_e::linear,
			.mip_filter = sampler_filter_e::linear,
			.border		= sampler_border_e::transparent,
		};
	}

	sampler_desc_t gfx_util_t::get_sampler_desc_nearest()
	{
		return {
			.anisotropy = 0,
			.min_lod	= 0.0f,
			.max_lod	= 16.0f,
			.lod_bias	= 0.0f,
			.address_u	= address_mode_e::clamp,
			.address_v	= address_mode_e::clamp,
			.min_filter = sampler_filter_e::nearest,
			.mag_filter = sampler_filter_e::nearest,
			.mip_filter = sampler_filter_e::nearest,
			.border		= sampler_border_e::transparent,
		};
	}

	sampler_desc_t gfx_util_t::get_sampler_desc_nearest_repeat()
	{
		return {
			.anisotropy = 0,
			.min_lod	= 0.0f,
			.max_lod	= 16.0f,
			.lod_bias	= 0.0f,
			.address_u	= address_mode_e::repeat,
			.address_v	= address_mode_e::repeat,
			.min_filter = sampler_filter_e::nearest,
			.mag_filter = sampler_filter_e::nearest,
			.mip_filter = sampler_filter_e::nearest,
			.border		= sampler_border_e::transparent,
		};
	}

	sampler_desc_t gfx_util_t::get_sampler_desc_shadow_2d()
	{
		return {
			.anisotropy	 = 0,
			.min_lod	 = 0.0f,
			.max_lod	 = 0.0f,
			.lod_bias	 = 0.0f,
			.address_u	 = address_mode_e::clamp,
			.address_v	 = address_mode_e::clamp,
			.min_filter	 = sampler_filter_e::linear,
			.mag_filter	 = sampler_filter_e::linear,
			.mip_filter	 = sampler_filter_e::nearest,
			.border		 = sampler_border_e::white,
			.compare	 = compare_op_e::lequal,
			.use_compare = true,
		};
	}

	sampler_desc_t gfx_util_t::get_sampler_desc_shadow_cube()
	{
		return {
			.anisotropy	 = 0,
			.min_lod	 = 0.0f,
			.max_lod	 = 0.0f,
			.lod_bias	 = 0.0f,
			.address_u	 = address_mode_e::clamp,
			.address_v	 = address_mode_e::clamp,
			.min_filter	 = sampler_filter_e::linear,
			.mag_filter	 = sampler_filter_e::linear,
			.mip_filter	 = sampler_filter_e::nearest,
			.border		 = sampler_border_e::white,
			.compare	 = compare_op_e::lequal,
			.use_compare = true,
		};
	}

}
