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
#include "editor/ui/widgets/editor_widgets_draws.hpp"
#include "editor/ui/editor_text_rasterization.hpp"
#include "editor/ui/panels/editor_theme.hpp"
#include <brc/core/runtime/resources/font.hpp>
#include <brc/core/runtime/ui/paint/paint.hpp>
#include <brc/core/runtime/ui/vg/vg_canvas.hpp>
#include <brc/core/math/vec2f.hpp>

namespace brc
{
	void editor_custom_draws_t::add_leaned_convex_rect(ui::vg_canvas_t& canvas, const vec2f_t& pos, const vec2f_t& size, f32 lean, const ui::vg_convex_paint_t& paint, const ui::ui_render_state_t& state, u32 draw_order)
	{
		const f32 skew = size.y * lean;

		const vec2f_t p0	  = {pos.x + skew, pos.y};
		const vec2f_t p1	  = {p0.x + size.x, pos.y};
		const vec2f_t p2	  = {pos.x + size.x, pos.y + size.y};
		const vec2f_t p3	  = {pos.x, pos.y + size.y};
		vec2f_t		  path[4] = {p0, p1, p2, p3};

		canvas.add_convex({path, 4}, paint, state, draw_order);
	}

	void editor_custom_draws_t::add_playhead_cap(ui::vg_canvas_t& canvas, const vec2f_t& pos, f32 scale, const font_runtime_t* font, const char* label, u32 length, const ui::paint_pipelines_t& pipelines, u32 draw_order)
	{
		const editor_theme_t& theme = editor_theme_t::get();
		const f32 half_width = PLAYHEAD_CAP_WIDTH * 0.5f * scale;
		const f32 height = 16.0f * scale;
		const f32 top = pos.y + 3.0f * scale;

		const ui::vg_rect_paint_t cap_paint{
			.fill_color_a	   = theme.color_playhead_fill,
			.fill_color_b	   = theme.color_playhead_fill,
			.outline_color	   = theme.color_accent_green,
			.rounding		   = theme.item_rounding * scale,
			.outline_thickness = scale,
			.rounding_segs	   = 4,
		};

		canvas.add_rect({pos.x - half_width, top}, {pos.x + half_width, top + height}, cap_paint, {.pipeline = pipelines.default_pipeline}, draw_order + 1);

		if (font == nullptr || font->face == nullptr)
			return;

		const ui::vg_text_paint_t text_paint{
			.font		 = font,
			.color		 = vec4f_t::one,
			.size_px	 = theme.text_small_px_size * scale,
			.raster_px	 = ui::get_text_raster_px(theme.text_small_px_size * scale),
			.raster_mode = editor_text_rasterization_t::get_rasterization_type(),
		};

		const vec2f_t size = ui::vg_canvas_t::measure_text(label, length, text_paint);
		canvas.add_text(label, length, {pos.x - size.x * 0.5f, top + (height - size.y) * 0.5f}, text_paint, {.pipeline = pipelines.text_pipeline}, draw_order + 2);
	}

	void editor_custom_draws_t::add_playhead_line(ui::vg_canvas_t& canvas, const vec2f_t& pos, f32 height, f32 scale, const ui::ui_render_state_t& state, u32 draw_order)
	{
		const editor_theme_t& theme = editor_theme_t::get();
		const f32 tint_half = 2.0f * scale;
		canvas.add_rect({pos.x - tint_half, pos.y}, {pos.x + tint_half, pos.y + height}, {.fill_color_a = theme.color_playhead_tint, .fill_color_b = theme.color_playhead_tint}, state, draw_order);
		canvas.add_line(pos, {pos.x, pos.y + height}, {.color = theme.color_accent_green, .thickness = 1.5f * scale}, state, draw_order);
	}
}
