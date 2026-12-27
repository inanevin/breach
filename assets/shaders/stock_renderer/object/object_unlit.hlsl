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

#include "stock_renderer/object/surface_common.hlsl"

BRC_MATERIAL_TEXTURE("albedo", brc_texture2d)
BRC_MATERIAL_TEXTURE("emissive", brc_texture2d)
BRC_MATERIAL_SAMPLER("albedo")
BRC_MATERIAL_SAMPLER("emissive")
BRC_MATERIAL_PARAM_VEC4("base_color_factor", brc_color)
BRC_MATERIAL_PARAM_VEC4("emissive_factor", brc_color_hdr)
BRC_MATERIAL_PARAM_F32("alpha_cutoff", 0.5, 0.0, 1.0)
BRC_MATERIAL_PARAM_VEC4("albedo_tiling_offset", brc_pack_uint2)
BRC_MATERIAL_PARAM_VEC4("emissive_tiling_offset", brc_pack_uint2)

struct material_data
{
	float4 base_color_factor;
	float4 emissive_factor;
	float alpha_cutoff;
	uint2 albedo_tiling_offset;
	uint2 emissive_tiling_offset;
};

float4 sample_albedo(float2 uv, brc_gpu_material mat, material_data mat_data)
{
	float2 albedo_uv = brc_transform_uv(uv, mat_data.albedo_tiling_offset);
	return brc_sample_material_tex2d(mat, 0, albedo_uv) * mat_data.base_color_factor;
}

float brc_eval_alpha_test(float2 uv, brc_gpu_material mat, material_data mat_data)
{
	return sample_albedo(uv, mat, mat_data).a - mat_data.alpha_cutoff;
}

brc_unlit_surface brc_eval_surface(brc_surface_input IN, brc_gpu_material mat, material_data mat_data)
{
	float2 emissive_uv = brc_transform_uv(IN.uv, mat_data.emissive_tiling_offset);

	brc_unlit_surface surface = brc_default_unlit_surface();
	surface.albedo = sample_albedo(IN.uv, mat, mat_data);
	surface.emissive = brc_sample_material_tex2d(mat, 1, emissive_uv).rgb * mat_data.emissive_factor.rgb;
	surface.alpha_cutoff = mat_data.alpha_cutoff;
	return surface;
}

#include "stock_renderer/object/unlit_pass.hlsl"
