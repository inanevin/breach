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

#include "stock_renderer/decal/decal_common.hlsl"

BRC_MATERIAL_PARAM_VEC4("tint", brc_color_hdr)
BRC_MATERIAL_PARAM_VEC4("orm")
BRC_MATERIAL_PARAM_VEC4("emissive", brc_color_hdr)

struct material_data
{
	float4 tint;
	float4 orm;
	float4 emissive;
};

brc_decal_surface brc_eval_decal(brc_decal_input IN, brc_gpu_material mat, material_data data)
{
	const float4 albedo = brc_sample_decal_texture(IN) * data.tint;

	brc_decal_surface surface;
	surface.albedo = albedo;
	surface.orm = float4(data.orm.rgb, albedo.a * data.orm.a);
	surface.emissive = float4(data.emissive.rgb, albedo.a * data.emissive.a);
	return surface;
}

#include "stock_renderer/decal/decal_pass.hlsl"
