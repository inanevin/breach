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

#include "stock_renderer/line/line_common.hlsl"

BRC_MATERIAL_TEXTURE("line", brc_texture2d)
BRC_MATERIAL_SAMPLER("line")
BRC_MATERIAL_PARAM_VEC4("tint", brc_color_hdr)

struct material_data
{
	float4 tint;
};

float4 brc_eval_line(brc_line_input IN, brc_gpu_material mat, material_data mat_data)
{
	return brc_sample_material_tex2d(mat, 0, IN.uv) * mat_data.tint * IN.color;
}

#include "stock_renderer/line/line_pass.hlsl"
