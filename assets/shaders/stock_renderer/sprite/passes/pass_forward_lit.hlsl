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

#include "stock_renderer/sprite/passes/sprite_vertex.hlsl"
#include "stock_renderer/lighting/forward_lighting.hlsl"

float4 PSMain(brc_sprite_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene;
	brc_sprite_surface surface = brc_eval_sprite_pixel(IN, scene);

	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	brc_gpu_view view_data = views[BRC_VIEW_INDEX];
	brc_gpu_view main_view_data = views[scene.main_view_index];

	float3 final_color = brc_evaluate_forward_lit(
		scene,
		view_data,
		main_view_data,
		IN.pos.xy,
		IN.world_pos,
		IN.world_normal,
		surface.color.rgb,
		1.0,
		1.0,
		0.0,
		float3(0.0, 0.0, 0.0));

	return float4(final_color, surface.color.a);
}
