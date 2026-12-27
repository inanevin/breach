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

#include "stock_renderer/lighting/ssao_common.hlsl"
#include "depth.hlsl"

[numthreads(8, 8, 1)]
void CSMain(uint3 dispatch_id : SV_DispatchThreadID)
{
	const brc_gpu_scene scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	const brc_gpu_ssao params = brc_get_cbv<brc_gpu_ssao>(scene.ssao_cbv);
	if (any(dispatch_id.xy >= params.quarter_size))
		return;

	StructuredBuffer<brc_gpu_view> views = brc_get_ssbo<brc_gpu_view>(scene.views_buffer);
	const brc_gpu_view view_data = views[BRC_VIEW_INDEX];

	Texture2D<float> source = brc_get_texture<Texture2D<float> >(view_data.depth_texture_index);
	RWTexture2DArray<float> destination = brc_get_texture<RWTexture2DArray<float> >(BRC_PASS0);

	const uint2 layer_offset = uint2(dispatch_id.z & 3, dispatch_id.z >> 2);
	const uint2 full_pixel = dispatch_id.xy * 4 + layer_offset;
	float view_depth = 0.0f;
	if (all(full_pixel < params.full_size))
	{
		const float device_depth = source.Load(int3(full_pixel, 0));
		if (!is_background(device_depth))
			view_depth = params.depth_unpack.x / (device_depth + params.depth_unpack.y);
	}
	destination[dispatch_id] = view_depth;
}
