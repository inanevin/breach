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

BRC_MATERIAL_PARAM_VEC4("zenith_color", brc_color)
BRC_MATERIAL_PARAM_VEC4("horizon_color", brc_color)
BRC_MATERIAL_PARAM_VEC4("ground_color", brc_color)

struct material_data
{
	float4 zenith_color;
	float4 horizon_color;
	float4 ground_color;
};

float3 brc_eval_sky(float3 direction, brc_gpu_material mat, material_data mat_data)
{
	const float horizon = direction.y;
	return horizon >= 0.0
		? lerp(mat_data.horizon_color.rgb, mat_data.zenith_color.rgb, saturate(horizon))
		: lerp(mat_data.horizon_color.rgb, mat_data.ground_color.rgb, saturate(-horizon));
}

#include "stock_renderer/sky/skybox_pass.hlsl"
