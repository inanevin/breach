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

#ifndef BRC_LPM_HLSL
#define BRC_LPM_HLSL

#include "stock_renderer/definitions/definitions.hlsl"

#define FFX_GPU
#define FFX_HLSL
#define LPM_NO_SETUP
#include "vendor/fidelityfx/ffx_core.h"

uint4 LpmFilterCtl(uint index)
{
	const brc_gpu_scene scene = brc_get_cbv<brc_gpu_scene>(BRC_SCENE_CBV);
	ConstantBuffer<brc_gpu_tonemap> data = brc_get_cbv<brc_gpu_tonemap>(scene.tonemap_cbv);
	return data.lpm_control[index];
}

#include "vendor/fidelityfx/lpm/ffx_lpm.h"

#endif
