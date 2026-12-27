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

#ifdef USE_SELECTION

float4 PSMain(brc_sprite_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene;
	brc_eval_sprite_pixel(IN, scene);
	return float4(1.0, 1.0, 1.0, 1.0);
}

#elif defined(WRITE_ID)

uint PSMain(brc_sprite_vs_output IN) : SV_TARGET
{
	brc_gpu_scene scene;
	brc_eval_sprite_pixel(IN, scene);
	return IN.entity_id;
}

#elif defined(USE_ZPREPASS)

void PSMain(brc_sprite_vs_output IN)
{
	brc_gpu_scene scene;
	brc_eval_sprite_pixel(IN, scene);
}

#endif
