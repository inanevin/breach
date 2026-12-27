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

#include "stock_renderer/sprite/particle_common.hlsl"

BRC_MATERIAL_TEXTURE("normal", brc_texture2d)
BRC_MATERIAL_SAMPLER("normal")
BRC_MATERIAL_PARAM_VEC4("tint", brc_color_hdr, 1.0, 1.0, 1.0, 1.0)
BRC_MATERIAL_PARAM_VEC4("emissive", brc_color_hdr, 0.0, 0.0, 0.0, 0.0)
BRC_MATERIAL_PARAM_F32("roughness", 0.85, 0.0, 1.0)
BRC_MATERIAL_PARAM_F32("metallic", 0.0, 0.0, 1.0)
BRC_MATERIAL_PARAM_F32("normal_strength", 1.0, 0.0, 2.0)
BRC_MATERIAL_PARAM_F32("spherical_normal", 0.5, 0.0, 1.0)

struct material_data
{
	float4 tint;
	float4 emissive;
	float roughness;
	float metallic;
	float normal_strength;
	float spherical_normal;
};

brc_particle_lit_surface brc_eval_particle_lit(brc_particle_lit_input IN, brc_gpu_material mat, material_data mat_data)
{
	const float3 raw_normal = mat_data.normal_strength > 0.001 ? brc_sample_material_tex2d(mat, 0, IN.uv).xyz : float3(0.5, 0.5, 1.0);

	brc_particle_lit_surface surface = brc_default_particle_lit_surface(IN);
	surface.albedo = brc_sample_particle_texture(IN) * IN.color * mat_data.tint;
	surface.normal = brc_eval_particle_world_normal(raw_normal, mat_data.normal_strength, mat_data.spherical_normal, IN);
	surface.emissive = mat_data.emissive.rgb;
	surface.roughness = saturate(mat_data.roughness);
	surface.metallic = saturate(mat_data.metallic);
	return surface;
}

#include "stock_renderer/sprite/particle_lit_pass.hlsl"
