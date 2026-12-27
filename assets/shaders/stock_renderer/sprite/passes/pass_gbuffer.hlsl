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
#ifdef BRC_GI_FEEDBACK
#include "stock_renderer/motion.hlsl"
#endif

struct ps_output
{
	float4 rt0 : SV_Target0;
	float4 rt1 : SV_Target1;
	float4 rt2 : SV_Target2;
	float4 rt3 : SV_Target3;
#ifdef BRC_GI_FEEDBACK
	float2 motion : SV_Target4;
#endif
};

ps_output PSMain(brc_sprite_vs_output IN)
{
	brc_gpu_scene scene;
	brc_sprite_surface surface = brc_eval_sprite_pixel(IN, scene);

	if (surface.color.a < surface.alpha_cutoff)
		discard;

	ps_output OUT;
	OUT.rt0 = float4(surface.color.rgb, 1.0);
	OUT.rt1 = float4(oct_encode(IN.world_normal), 0.0, 0.0);
	OUT.rt2 = float4(1.0, 1.0, 0.0, 0.0);
	OUT.rt3 = float4(0.0, 0.0, 0.0, 1.0);
#ifdef BRC_GI_FEEDBACK
	OUT.motion = brc_get_motion_vector(IN.current_clip, IN.previous_clip);
#endif
	return OUT;
}
