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

struct vs_input
{
	float3 position : POSITION0;
	float4 color : COLOR0;
	float depth_mode : TEXCOORD0;
};

struct vs_output
{
	float4 pos : SV_POSITION;
	float4 color : COLOR0;
	nointerpolation float depth_mode : TEXCOORD0;
};

vs_output VSMain(vs_input input)
{
	const brc_gpu_scene scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	const brc_gpu_view view_data = views[BRC_VIEW_INDEX];

	vs_output output;
	output.pos = mul(view_data.view_proj, float4(input.position, 1.0));
	output.color = input.color;
	output.depth_mode = input.depth_mode;
	return output;
}

float4 PSMain(vs_output input) : SV_TARGET
{
	if (input.depth_mode < 0.5)
	{
		const brc_gpu_scene scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
		StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
		const brc_gpu_view view_data = views[BRC_VIEW_INDEX];
		Texture2D<float> depth_texture = brc_get_texture<Texture2D<float> >(view_data.depth_texture_index);
		float scene_depth = depth_texture.Load(int3(uint2(input.pos.xy), 0));

		if (scene_depth > 0.000001 && input.pos.z + 0.00005 < scene_depth)
			discard;
	}

	return input.color;
}
