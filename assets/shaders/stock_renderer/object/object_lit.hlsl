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
BRC_MATERIAL_TEXTURE("normal", brc_texture2d)
BRC_MATERIAL_TEXTURE("orm", brc_texture2d)
BRC_MATERIAL_TEXTURE("emissive", brc_texture2d)
BRC_MATERIAL_SAMPLER("albedo")
BRC_MATERIAL_SAMPLER("normal")
BRC_MATERIAL_SAMPLER("orm")
BRC_MATERIAL_SAMPLER("emissive")
BRC_MATERIAL_PARAM_VEC4("base_color_factor", brc_color)
BRC_MATERIAL_PARAM_VEC4("emissive_factor", brc_color_hdr)
BRC_MATERIAL_PARAM_F32("ao_multiplier", 1.0, 0.0, 1.0)
BRC_MATERIAL_PARAM_F32("roughness_multiplier", 1.0, 0.0, 1.0)
BRC_MATERIAL_PARAM_F32("metallic_multiplier", 1.0, 0.0, 1.0)
BRC_MATERIAL_PARAM_F32("normal_strength", 1.0, 0.0, 2.0)
BRC_MATERIAL_PARAM_F32("alpha_cutoff", 0.5, 0.0, 1.0)
BRC_MATERIAL_PARAM_VEC4("albedo_tiling_offset", brc_pack_uint2)
BRC_MATERIAL_PARAM_VEC4("normal_tiling_offset", brc_pack_uint2)
BRC_MATERIAL_PARAM_VEC4("orm_tiling_offset", brc_pack_uint2)
BRC_MATERIAL_PARAM_VEC4("emissive_tiling_offset", brc_pack_uint2)

struct material_data
{
	float4 base_color_factor;
	float4 emissive_factor;
	float ao_multiplier;
	float roughness_multiplier;
	float metallic_multiplier;
	float normal_strength;
	float alpha_cutoff;
	uint2 albedo_tiling_offset;
	uint2 normal_tiling_offset;
	uint2 orm_tiling_offset;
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

brc_lit_surface brc_eval_surface(brc_surface_input IN, brc_gpu_material mat, material_data mat_data)
{
	float2 normal_uv = brc_transform_uv(IN.uv, mat_data.normal_tiling_offset);
	float2 orm_uv = brc_transform_uv(IN.uv, mat_data.orm_tiling_offset);
	float2 emissive_uv = brc_transform_uv(IN.uv, mat_data.emissive_tiling_offset);

	float3 raw_normal = brc_sample_material_tex2d(mat, 1, normal_uv).xyz;
	float3 orm = brc_sample_material_tex2d(mat, 2, orm_uv).rgb;
	float3 emissive = brc_sample_material_tex2d(mat, 3, emissive_uv).rgb;

	brc_lit_surface surface = brc_default_lit_surface(IN);
	surface.albedo = sample_albedo(IN.uv, mat, mat_data);
	surface.normal = brc_unpack_world_normal(raw_normal, mat_data.normal_strength, IN);
	surface.emissive = emissive * mat_data.emissive_factor.rgb;
	surface.ambient_occlusion = saturate(orm.r * mat_data.ao_multiplier);
	surface.roughness = saturate(orm.g * mat_data.roughness_multiplier);
	surface.metallic = saturate(orm.b * mat_data.metallic_multiplier);
	surface.alpha_cutoff = mat_data.alpha_cutoff;
	return surface;
}

#include "stock_renderer/object/lit_pass.hlsl"
