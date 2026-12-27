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

#include "stock_renderer/sprite/passes/particle_vertex.hlsl"
#include "stock_renderer/lighting/fog.hlsl"

float4 brc_eval_particle_pixel(brc_particle_vs_output IN, out brc_gpu_scene scene)
{
	scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	StructuredBuffer<brc_gpu_material> materials = brc_get_ssbo<brc_gpu_material>(scene.materials_buffer);
	brc_gpu_material mat = materials[IN.material_index];
	material_data mat_data = brc_get_cbv_non_uniform<material_data>(mat.parameter_buffer_index);

	brc_particle_input particle_in;
	particle_in.uv = IN.uv;
	particle_in.world_pos = IN.world_pos;
	particle_in.color = IN.color;
	particle_in.texture_index = IN.texture_index;
	particle_in.is_linear_sample = IN.is_linear_sample;

	float4 color = brc_eval_particle(particle_in, mat, mat_data);
	clip(color.a - 0.001);

#ifdef PARTICLE_PREMULTIPLIED_ALPHA
	color.rgb *= color.a;
#endif

	return color;
}

#ifdef USE_SELECTION

float4 PSMain(brc_particle_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene;
	brc_eval_particle_pixel(IN, scene);
	return float4(1.0, 1.0, 1.0, 1.0);
}

#elif defined(WRITE_ID)

uint PSMain(brc_particle_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene;
	brc_eval_particle_pixel(IN, scene);
	return IN.entity_id;
}

#else

float4 PSMain(brc_particle_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene;
	float4 color = brc_eval_particle_pixel(IN, scene);

	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	brc_gpu_view view_data = views[BRC_VIEW_INDEX];

	if ((view_data.flags & BRC_VIEW_FLAG_SAMPLE_FOG) != 0)
		color.rgb = brc_apply_fog(color.rgb, IN.world_pos, view_data.camera_pos.xyz, scene.fog);

	return color;
}

#endif
