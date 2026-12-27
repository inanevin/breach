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

struct vs_output
{
	float4 pos : SV_POSITION;
	float2 uv : TEXCOORD0;
#ifdef USE_ALPHA_CUTOFF
	nointerpolation uint material_index : TEXCOORD1;
#endif
};

vs_output VSMain(uint vertex_id : SV_VertexID, uint instance_id : SV_InstanceID)
{
	brc_mesh_vertex_result v = brc_transform_mesh_vertex(vertex_id, instance_id, false);

	vs_output OUT;
	OUT.pos = v.clip_pos;
	OUT.uv = v.uv;
#ifdef USE_ALPHA_CUTOFF
	OUT.material_index = v.material_index;
#endif
	return OUT;
}

#ifdef USE_ALPHA_CUTOFF
void PSMain(vs_output IN)
{
	brc_gpu_scene scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	StructuredBuffer<brc_gpu_material> materials = brc_get_ssbo<brc_gpu_material>(scene.materials_buffer);
	brc_gpu_material mat = materials[IN.material_index];
	material_data mat_data = brc_get_cbv_non_uniform<material_data>(mat.parameter_buffer_index);

	if (brc_eval_alpha_test(IN.uv, mat, mat_data) < 0.0)
		discard;
}
#endif
