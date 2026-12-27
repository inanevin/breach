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

#include "stock_renderer/definitions/definitions.hlsl"
#include "stock_renderer/lighting/fog.hlsl"

struct brc_skybox_vs_output
{
	float4 pos : SV_POSITION;
	float3 direction : TEXCOORD0;
};

static const float3 BRC_SKYBOX_VERTICES[36] = {
	float3(-1.0, -1.0, -1.0), float3(-1.0, 1.0, -1.0), float3(1.0, 1.0, -1.0),
	float3(1.0, 1.0, -1.0), float3(1.0, -1.0, -1.0), float3(-1.0, -1.0, -1.0),
	float3(-1.0, -1.0, 1.0), float3(1.0, -1.0, 1.0), float3(1.0, 1.0, 1.0),
	float3(1.0, 1.0, 1.0), float3(-1.0, 1.0, 1.0), float3(-1.0, -1.0, 1.0),
	float3(-1.0, 1.0, -1.0), float3(-1.0, 1.0, 1.0), float3(1.0, 1.0, 1.0),
	float3(1.0, 1.0, 1.0), float3(1.0, 1.0, -1.0), float3(-1.0, 1.0, -1.0),
	float3(-1.0, -1.0, -1.0), float3(1.0, -1.0, -1.0), float3(1.0, -1.0, 1.0),
	float3(1.0, -1.0, 1.0), float3(-1.0, -1.0, 1.0), float3(-1.0, -1.0, -1.0),
	float3(-1.0, -1.0, 1.0), float3(-1.0, 1.0, 1.0), float3(-1.0, 1.0, -1.0),
	float3(-1.0, 1.0, -1.0), float3(-1.0, -1.0, -1.0), float3(-1.0, -1.0, 1.0),
	float3(1.0, -1.0, -1.0), float3(1.0, 1.0, -1.0), float3(1.0, 1.0, 1.0),
	float3(1.0, 1.0, 1.0), float3(1.0, -1.0, 1.0), float3(1.0, -1.0, -1.0)
};

brc_skybox_vs_output VSMain(uint vertex_id : SV_VertexID)
{
	brc_gpu_scene scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	brc_gpu_view view_data = views[BRC_VIEW_INDEX];

	brc_skybox_vs_output OUT;
	OUT.direction = BRC_SKYBOX_VERTICES[vertex_id];
	const float4 clip = mul(view_data.view_proj, float4(OUT.direction, 0.0));
	OUT.pos = float4(clip.xy, 0.0, clip.w);
	return OUT;
}

float4 PSMain(brc_skybox_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	StructuredBuffer<brc_gpu_material> materials = brc_get_ssbo<brc_gpu_material>(scene.materials_buffer);

	brc_gpu_view view_data = views[BRC_VIEW_INDEX];
	brc_gpu_material mat = materials[BRC_DRAW_ID];
	material_data mat_data = brc_get_cbv_non_uniform<material_data>(mat.parameter_buffer_index);

	const float3 direction = normalize(IN.direction);
	float3 color = brc_eval_sky(direction, mat, mat_data) * scene.lighting.environment_intensity;

	if ((view_data.flags & BRC_VIEW_FLAG_SAMPLE_FOG) != 0)
		color = brc_apply_fog(color, view_data.camera_pos.xyz + direction * view_data.far_plane, view_data.camera_pos.xyz, scene.fog);

	return float4(color, 1.0);
}
