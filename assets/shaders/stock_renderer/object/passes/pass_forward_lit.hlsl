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

#include "stock_renderer/object/passes/vertex_transform.hlsl"
#include "stock_renderer/lighting/forward_lighting.hlsl"

struct vs_output
{
	float4 pos : SV_POSITION;
	float3 world_pos : TEXCOORD0;
	float3 world_norm : TEXCOORD1;
	float3 world_tan : TEXCOORD2;
	float3 world_bit : TEXCOORD3;
	float2 uv : TEXCOORD4;
	nointerpolation uint material_index : TEXCOORD5;
};

vs_output VSMain(uint vertex_id : SV_VertexID, uint instance_id : SV_InstanceID)
{
	brc_mesh_vertex_result v = brc_transform_mesh_vertex(vertex_id, instance_id, true);

	vs_output OUT;
	OUT.pos = v.clip_pos;
	OUT.world_pos = v.world_pos;
	OUT.world_norm = v.world_normal;
	OUT.world_tan = v.world_tangent;
	OUT.world_bit = v.world_bitangent;
	OUT.uv = v.uv;
	OUT.material_index = v.material_index;
	return OUT;
}

float4 PSMain(vs_output IN, bool is_front_face : SV_IsFrontFace) : SV_TARGET
{
	brc_gpu_scene scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	StructuredBuffer<brc_gpu_material> materials = brc_get_ssbo<brc_gpu_material>(scene.materials_buffer);

	brc_gpu_view view_data = views[BRC_VIEW_INDEX];
	brc_gpu_view main_view_data = views[scene.main_view_index];
	brc_gpu_material mat = materials[IN.material_index];
	material_data mat_data = brc_get_cbv_non_uniform<material_data>(mat.parameter_buffer_index);

	brc_surface_input surface_in;
	surface_in.world_pos = IN.world_pos;
	surface_in.world_normal = IN.world_norm;
	surface_in.world_tangent = IN.world_tan;
	surface_in.world_bitangent = IN.world_bit;
	surface_in.uv = IN.uv;
	surface_in.is_front_face = is_front_face;

	brc_lit_surface surface = brc_eval_surface(surface_in, mat, mat_data);

#ifdef USE_ALPHA_CUTOFF
	if (surface.albedo.a < surface.alpha_cutoff)
		discard;
#endif

	float3 final_color = brc_evaluate_forward_lit(
		scene,
		view_data,
		main_view_data,
		IN.pos.xy,
		IN.world_pos,
		surface.normal,
		surface.albedo.rgb,
		surface.ambient_occlusion,
		surface.roughness,
		surface.metallic,
		surface.emissive);

	return float4(final_color, surface.albedo.a);
}
