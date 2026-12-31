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

#ifndef BRC_OBJECT_VERTEX_TRANSFORM_HLSL
#define BRC_OBJECT_VERTEX_TRANSFORM_HLSL

#include "stock_renderer/object/surface_common.hlsl"

struct brc_mesh_vertex_result
{
	float4 clip_pos;
	float3 world_pos;
	float3 world_normal;
	float3 world_tangent;
	float3 world_bitangent;
	float2 uv;
	uint material_index;
	uint material_slot;
	uint entity_id;
#if defined(USE_GBUFFER) && defined(BRC_GI_FEEDBACK)
	float4 previous_clip_pos;
#endif
};

brc_mesh_vertex_result brc_transform_mesh_vertex(uint vertex_id, uint instance_id, bool compute_basis)
{
	const brc_gpu_scene scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	StructuredBuffer<brc_gpu_entity> entities = brc_get_ssbo<brc_gpu_entity>(scene.entities_buffer);
	StructuredBuffer<brc_gpu_mesh_instance> instances = brc_get_ssbo<brc_gpu_mesh_instance>(scene.mesh_instances_buffer);

	const brc_gpu_view view_data = views[BRC_VIEW_INDEX];
	const brc_gpu_mesh_instance instance = instances[BRC_DRAW_ID + instance_id];
	const uint entity_index = instance.entity_index & 0x00FFFFFF;
	const uint material_slot = (instance.entity_index >> 24) & 0xFF;
	const brc_gpu_entity entity = entities[entity_index];
	const uint vertex_index = instance.vertex_offset + vertex_id;

#ifdef USE_SKINNING
	StructuredBuffer<brc_gpu_skinned_vertex> skinned_vertices = brc_get_ssbo<brc_gpu_skinned_vertex>(scene.skinned_vertices_buffer);
	const brc_gpu_skinned_vertex pulled = skinned_vertices[vertex_index];
#else
	StructuredBuffer<brc_gpu_vertex> static_vertices = brc_get_ssbo<brc_gpu_vertex>(scene.static_vertices_buffer);
	const brc_gpu_vertex pulled = static_vertices[vertex_index];
#endif

	const float4 unpacked_tangent = compute_basis ? brc_unpack_direction_10_10_10_2(pulled.tangent) : float4(1.0, 0.0, 0.0, 1.0);

	brc_vertex_data v;
	v.local_pos = pulled.pos;
	v.local_normal = compute_basis ? brc_unpack_direction_10_10_10_2(pulled.normal).xyz : float3(0.0, 1.0, 0.0);
	v.local_tangent = unpacked_tangent.xyz;
	v.uv = pulled.uv;

#ifdef BRC_CUSTOM_VERTEX
	StructuredBuffer<brc_gpu_material> materials = brc_get_ssbo<brc_gpu_material>(scene.materials_buffer);
	brc_gpu_material mat = materials[instance.material_index];
	material_data mat_data = brc_get_cbv_non_uniform<material_data>(mat.parameter_buffer_index);
	brc_modify_vertex(v, entity, mat, mat_data);
#endif

#if defined(USE_GBUFFER) && defined(BRC_GI_FEEDBACK)
	StructuredBuffer<brc_gpu_entity_previous> previous_entities = brc_get_ssbo<brc_gpu_entity_previous>(scene.previous_entities_buffer);
	float4 previous_obj_pos = float4(v.local_pos, 1.0);
#endif

	float4 obj_pos;
	float3 obj_norm = v.local_normal;
	float3 obj_tan = v.local_tangent;

#ifdef USE_SKINNING
	StructuredBuffer<brc_gpu_bone> bones = brc_get_ssbo<brc_gpu_bone>(scene.bones_buffer);
	float3 skinned_pos = float3(0.0, 0.0, 0.0);
#if defined(USE_GBUFFER) && defined(BRC_GI_FEEDBACK)
	StructuredBuffer<brc_gpu_bone_previous> previous_bones = brc_get_ssbo<brc_gpu_bone_previous>(scene.previous_bones_buffer);
	previous_obj_pos = 0.0;
#endif
	float3 skinned_normal = float3(0.0, 0.0, 0.0);
	float3 skinned_tangent = float3(0.0, 0.0, 0.0);

	[unroll]
	for (int i = 0; i < 4; ++i)
	{
		const uint bone_index = instance.skinning_index + pulled.bone_indices[i];
		const float weight = pulled.bone_weights[i];
		const column_major float3x4 bone_mat = bones[bone_index].model;

		skinned_pos += mul(bone_mat, float4(v.local_pos, 1.0)) * weight;
#if defined(USE_GBUFFER) && defined(BRC_GI_FEEDBACK)
		previous_obj_pos.xyz += mul(previous_bones[bone_index].model, float4(v.local_pos, 1.0)) * weight;
		previous_obj_pos.w += weight;
#endif
		if (compute_basis)
		{
			skinned_normal += mul((float3x3)bone_mat, v.local_normal) * weight;
			skinned_tangent += mul((float3x3)bone_mat, v.local_tangent) * weight;
		}
	}

	obj_pos = float4(skinned_pos, 1.0);
	obj_norm = skinned_normal;
	obj_tan = skinned_tangent;
#else
	obj_pos = float4(v.local_pos, 1.0);
#endif

	const float3 world_pos = mul(entity.model, obj_pos);
	precise float4 clip_pos = mul(view_data.view_proj, float4(world_pos, 1.0));

	brc_mesh_vertex_result result;
	result.clip_pos = clip_pos;
	result.world_pos = world_pos;
	result.world_normal = float3(0.0, 1.0, 0.0);
	result.world_tangent = float3(1.0, 0.0, 0.0);
	result.world_bitangent = float3(0.0, 0.0, 1.0);
	result.uv = v.uv;
	result.material_index = instance.material_index;
	result.material_slot = material_slot;
	result.entity_id = entity.entity_id;

#if defined(USE_GBUFFER) && defined(BRC_GI_FEEDBACK)
	const float3 previous_world_pos = mul(previous_entities[entity_index].model, previous_obj_pos);
	result.previous_clip_pos = scene.gi.reset_history != 0 ? clip_pos : mul(scene.gi.previous_view_proj, float4(previous_world_pos, 1.0));
#endif

	if (compute_basis)
	{
		const float3 raw_normal = mul(entity.normal_matrix, obj_norm);
		const float raw_normal_len_sq = dot(raw_normal, raw_normal);
		const float3 world_normal = raw_normal_len_sq > 1e-8 ? raw_normal * rsqrt(raw_normal_len_sq) : float3(0.0, 1.0, 0.0);

		const float3 raw_tangent = mul(entity.normal_matrix, obj_tan);
		const float3 ortho_tangent = raw_tangent - world_normal * dot(world_normal, raw_tangent);
		const float ortho_tangent_len_sq = dot(ortho_tangent, ortho_tangent);

		float3 world_tangent;
		if (ortho_tangent_len_sq > 1e-8)
		{
			world_tangent = ortho_tangent * rsqrt(ortho_tangent_len_sq);
		}
		else
		{
			const float3 fallback_axis = abs(world_normal.z) < 0.999 ? float3(0.0, 0.0, 1.0) : float3(0.0, 1.0, 0.0);
			world_tangent = normalize(cross(fallback_axis, world_normal));
		}

		result.world_normal = world_normal;
		result.world_tangent = world_tangent;
		result.world_bitangent = normalize(cross(world_normal, world_tangent)) * unpacked_tangent.w;
	}

	return result;
}

#endif
