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

#pragma once

#include "editor/editor_exports.hpp"

#include <brc/core/common/size_definitions.hpp>
#include <brc/core/math/vec2f.hpp>
#include <brc/core/runtime/ui/ui_common.hpp>

namespace brc::ui
{
	struct paint_pipelines_t;
	class vg_canvas_t;
}

namespace brc
{
	class vec2f;

	class BRC_EDITOR_API editor_custom_draws_t final
	{
	public:
		static inline constexpr f32 PLAYHEAD_CAP_WIDTH = 38.0f;

		static void add_leaned_convex_rect(ui::vg_canvas_t& canvas, const vec2f_t& pos, const vec2f_t& size, f32 lean, const ui::vg_convex_paint_t& paint, const ui::ui_render_state_t& state, u32 draw_order);
		static void add_playhead_cap(ui::vg_canvas_t& canvas, const vec2f_t& pos, f32 scale, const font_runtime_t* font, const char* label, u32 length, const ui::paint_pipelines_t& pipelines, u32 draw_order);
		static void add_playhead_line(ui::vg_canvas_t& canvas, const vec2f_t& pos, f32 height, f32 scale, const ui::ui_render_state_t& state, u32 draw_order);
	};
}
