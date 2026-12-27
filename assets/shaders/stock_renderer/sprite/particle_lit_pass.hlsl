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

#define BRC_PARTICLE_LIT
#include "stock_renderer/sprite/passes/particle_vertex.hlsl"
#if !defined(USE_SELECTION) && !defined(WRITE_ID)
#include "stock_renderer/lighting/forward_lighting.hlsl"
#endif

brc_particle_lit_surface brc_eval_particle_lit_pixel(brc_particle_vs_output IN, out brc_gpu_scene scene, out brc_gpu_view view_data)
{
	scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	StructuredBuffer<brc_gpu_material> materials = brc_get_ssbo<brc_gpu_material>(scene.materials_buffer);

	view_data = views[BRC_VIEW_INDEX];
	brc_gpu_material mat = materials[IN.material_index];
	material_data mat_data = brc_get_cbv_non_uniform<material_data>(mat.parameter_buffer_index);

	float3 geometric_normal = normalize(IN.world_normal);
	const float3 view_dir = normalize(view_data.camera_pos.xyz - IN.world_pos);

	if ((mat.flags & BRC_MATERIAL_FLAG_DOUBLE_SIDED) != 0 && dot(geometric_normal, view_dir) < 0.0)
		geometric_normal = -geometric_normal;

	brc_particle_lit_input particle_in;
	particle_in.uv = IN.uv;
	particle_in.local_uv = IN.local_uv;
	particle_in.world_pos = IN.world_pos;
	particle_in.world_normal = geometric_normal;
	particle_in.world_tangent = normalize(IN.world_tangent);
	particle_in.world_bitangent = normalize(IN.world_bitangent);
	particle_in.color = IN.color;
	particle_in.texture_index = IN.texture_index;
	particle_in.is_linear_sample = IN.is_linear_sample;

	brc_particle_lit_surface surface = brc_eval_particle_lit(particle_in, mat, mat_data);
	clip(surface.albedo.a - 0.001);
	return surface;
}

#ifdef USE_SELECTION

float4 PSMain(brc_particle_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene;
	brc_gpu_view view_data;
	brc_eval_particle_lit_pixel(IN, scene, view_data);
	return float4(1.0, 1.0, 1.0, 1.0);
}

#elif defined(WRITE_ID)

uint PSMain(brc_particle_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene;
	brc_gpu_view view_data;
	brc_eval_particle_lit_pixel(IN, scene, view_data);
	return IN.entity_id;
}

#else

float4 PSMain(brc_particle_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene;
	brc_gpu_view view_data;
	brc_particle_lit_surface surface = brc_eval_particle_lit_pixel(IN, scene, view_data);

	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	brc_gpu_view main_view_data = views[scene.main_view_index];

#ifdef PARTICLE_ADDITIVE
	const bool apply_standard_fog = false;
#else
	const bool apply_standard_fog = true;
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
		surface.emissive,
		apply_standard_fog);

#ifdef PARTICLE_ADDITIVE
	if ((view_data.flags & BRC_VIEW_FLAG_SAMPLE_FOG) != 0)
		final_color *= 1.0 - brc_evaluate_fog_amount(IN.world_pos, view_data.camera_pos.xyz, scene.fog);
#endif

#ifdef PARTICLE_PREMULTIPLIED_ALPHA
	final_color *= surface.albedo.a;
#endif

	return float4(final_color, surface.albedo.a);
}

#endif
