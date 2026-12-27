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

#ifndef BRC_FORWARD_LIGHTING_HLSL
#define BRC_FORWARD_LIGHTING_HLSL

#include "stock_renderer/definitions/definitions.hlsl"
#include "stock_renderer/lighting/light.hlsl"
#include "stock_renderer/lighting/clustered_lighting.hlsl"
#include "stock_renderer/lighting/fog.hlsl"

float3 brc_evaluate_forward_lit(
	brc_gpu_scene scene,
	brc_gpu_view view_data,
	brc_gpu_view main_view_data,
	float2 screen_pos,
	float3 world_pos,
	float3 world_normal,
	float3 albedo,
	float ambient_occlusion,
	float roughness,
	float metallic,
	float3 emissive,
	bool apply_fog = true)
{
	StructuredBuffer<brc_gpu_light> light_buffer = brc_get_ssbo<brc_gpu_light>(scene.lights_buffer);
	StructuredBuffer<brc_gpu_shadow_view> shadow_buffer = brc_get_ssbo<brc_gpu_shadow_view>(scene.shadow_views_buffer);
	StructuredBuffer<brc_gpu_reflection_probe> reflection_probe_buffer = brc_get_ssbo<brc_gpu_reflection_probe>(scene.reflection_probes_buffer);
	StructuredBuffer<brc_gpu_light_cluster> cluster_buffer = brc_get_ssbo<brc_gpu_light_cluster>(scene.cluster_buffer);
	StructuredBuffer<uint> cluster_light_indices = brc_get_ssbo<uint>(scene.cluster_light_indices_buffer);

	float view_depth = abs(mul(view_data.view, float4(world_pos, 1.0)).z);
	uint cluster_index = view_data.cluster_buffer_offset + brc_get_light_cluster_index((uint2)screen_pos, view_depth, view_data.cluster_dims, view_data.cluster_depth);
	brc_gpu_light_cluster cluster = cluster_buffer[cluster_index];

	surface_lighting_data surface;
	surface.world_pos = world_pos;
	surface.view_direction = normalize(view_data.camera_pos.xyz - world_pos);
	surface.normal = world_normal;
	surface.albedo = albedo;
	surface.ambient_occlusion = ambient_occlusion;
	surface.roughness = roughness;
	surface.metallic = metallic;

	scene_lighting_data scene_lighting;
	scene_lighting.view = main_view_data.view;
	scene_lighting.light_counts = scene.lighting.light_counts;

	float3 lighting = scene.lighting.ambient_color.rgb * albedo * ambient_occlusion;
	lighting += evaluate_clustered_scene_lighting(
		surface,
		scene_lighting,
		light_buffer,
		shadow_buffer,
		cluster_light_indices,
		cluster.light_offset,
		cluster.light_count,
		brc_smp_shadow,
		brc_smp_shadow_cube,
		brc_smp_linear).color;

	if ((view_data.flags & BRC_VIEW_FLAG_SAMPLE_REFLECTIONS) != 0)
	{
		lighting += evaluate_reflection_probe_lighting(
			surface,
			reflection_probe_buffer,
			scene.lighting.reflection_probe_count,
			scene.brdf_lut_texture,
			0.0.xx,
			false,
			brc_smp_linear).color;
	}

	float3 final_color = lighting + emissive;

	if (apply_fog && (view_data.flags & BRC_VIEW_FLAG_SAMPLE_FOG) != 0)
		final_color = brc_apply_fog(final_color, world_pos, view_data.camera_pos.xyz, scene.fog);

	return final_color;
}

#endif
