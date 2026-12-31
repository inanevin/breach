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
#include "editor/ui/editor_modal_controller.hpp"
#include "editor/ui/editor_text_rasterization.hpp"
#include "editor/ui/panels/editor_theme.hpp"
#include "editor/ui/widgets/editor_widget_button.hpp"
#include "editor/ui/widgets/editor_widgets_frames.hpp"

#include <brc/core/data/string_view.hpp>
#include <brc/core/math/math.hpp>
#include <brc/core/platform/process.hpp>
#include <brc/core/runtime/ui/ui_context.hpp>

namespace brc
{
#define MODAL_TITLE_TEXT_CAPACITY	  256u
#define MODAL_DESCRIPTION_BLOCK_BYTES 4096u
#define MODAL_MAX_HEIGHT_RATIO		  0.8f
#define MODAL_COPIED_FEEDBACK_SECS	  2.0f

	namespace
	{
		constexpr u32 MODAL_FG_DRAW_ORDER = 60000u;
		constexpr u32 MODAL_DRAW_ORDER	  = 60001u;

		editor_modal_controller_t* s_controllers[editor_modal_controller_t::MAX_CONTROLLERS] = {};
		u32						   s_controller_count										 = 0;

		vec4f_t get_title_color(editor_modal_severity_e severity)
		{
			const editor_theme_t& theme = editor_theme_t::get();
			switch (severity)
			{
			case editor_modal_severity_e::error:
				return theme.color_accent_err;
			case editor_modal_severity_e::warning:
				return theme.color_accent_warn;
			default:
				return theme.color_accent1;
			}
		}
	}

	void editor_modal_controller_t::handle_button_click(ui::input_router_t& router, ui::widget_id_t id, const vec2f_t& pos, ui::mouse_button_e btn, void* user_data)
	{
		static_cast<editor_modal_controller_t*>(user_data)->on_button_click(id, btn);
	}

	void editor_modal_controller_t::on_foreground_tick(ui::ui_context_t& ui, ui::widget_id_t id, f32 dt_seconds, void* user_data)
	{
		editor_modal_controller_t& controller = *static_cast<editor_modal_controller_t*>(user_data);

		if (controller._visible && controller._target_frame_width_px > 0.0f)
			controller.update_window_width();

		if (controller._copy_feedback_timer > 0.0f)
		{
			controller._copy_feedback_timer -= dt_seconds;

			if (controller._copy_feedback_timer <= 0.0f)
			{
				controller._copy_feedback_timer = 0.0f;
				controller._copy_button->set_text("Copy");
			}
		}
	}

	void editor_modal_controller_t::init(ui::ui_context_t& ui)
	{
		BRC_ASSERT(s_controller_count < MAX_CONTROLLERS);

		_ui							= &ui;
		ui::layout_tree_t&	  tree	= ui.get_tree();
		ui::paint_layer_t&	  paint = ui.get_paint();
		const editor_theme_t& theme = editor_theme_t::get();

		_foreground = ui.allocate_widget();
		ui.set_widget_debug_name(_foreground, "modal_foreground");
		tree.attach(ui.get_root(), _foreground);
		tree.draw_order(_foreground) = MODAL_DRAW_ORDER;

		ui::layout_in_t& foreground_in = tree.in(_foreground);
		foreground_in.size_mode_x	   = ui::axis_mode_e::parent_relative;
		foreground_in.size_mode_y	   = ui::axis_mode_e::parent_relative;
		foreground_in.size_value	   = {1.0f, 1.0f};
		ui.set_pre_layout_tick(_foreground, on_foreground_tick, this);

		const ui::widget_id_t dimmer = ui.allocate_widget();
		ui.set_widget_debug_name(dimmer, "modal_dimmer");
		tree.attach(_foreground, dimmer);
		tree.draw_order(dimmer) = MODAL_FG_DRAW_ORDER;

		ui::layout_in_t& dimmer_in = tree.in(dimmer);
		dimmer_in.flags			   = ui::wf_visible | ui::wf_input;
		dimmer_in.size_mode_x	   = ui::axis_mode_e::parent_relative;
		dimmer_in.size_mode_y	   = ui::axis_mode_e::parent_relative;
		dimmer_in.size_value	   = {1.0f, 1.0f};

		ui::vg_rect_paint_t dimmer_rect = {};
		dimmer_rect.fill_color_a		= {0.0f, 0.0f, 0.0f, 0.5f};
		dimmer_rect.fill_color_b		= {0.0f, 0.0f, 0.0f, 0.5f};
		paint.set_rect(dimmer, dimmer_rect);

		_window = ui.allocate_widget();
		ui.set_widget_debug_name(_window, "modal_window");
		tree.attach(_foreground, _window);

		ui::layout_in_t& window_in = tree.in(_window);
		window_in.pos_mode_x	   = ui::pos_mode_e::relative_in_parent;
		window_in.pos_mode_y	   = ui::pos_mode_e::relative_in_parent;
		window_in.pos_value		   = {0.5f, 0.5f};
		window_in.anchor_x		   = ui::anchor_e::center;
		window_in.anchor_y		   = ui::anchor_e::center;
		window_in.size_mode_x	   = ui::axis_mode_e::fixed;
		window_in.size_mode_y	   = ui::axis_mode_e::sum_children;
		window_in.size_value.x	   = DEFAULT_FRAME_WIDTH_PX;
		window_in.flow			   = ui::flow_e::column;
		window_in.child_spacing	   = theme.margin_vertical * 2.0f;
		window_in.child_margins	   = {theme.margin_vertical * 4.0f, theme.margin_horizontal * 3.0f, theme.margin_vertical * 3.0f, theme.margin_horizontal * 3.0f};
		window_in.child_clip_mode  = ui::clip_mode_e::scissor_rect;

		editor_widgets_frames_t::make_frame_modal(ui, _window);

		_title = ui.allocate_widget();
		ui.set_widget_debug_name(_title, "modal_title");
		tree.attach(_window, _title);
		paint.set_text(_title, nullptr, 0, {.font = theme.font_title, .color = theme.color_accent1, .point_size = theme.text_big_px_size, .spacing = 0, .raster_mode = editor_text_rasterization_t::get_rasterization_type()});

		_description = ui.allocate_widget();
		ui.set_widget_debug_name(_description, "modal_description");
		tree.attach(_window, _description);

		ui::layout_in_t& description_in = tree.in(_description);
		description_in.flags			= ui::wf_visible | ui::wf_input | ui::wf_scroll_y | ui::wf_custom_solve;
		description_in.size_mode_x		= ui::axis_mode_e::parent_relative;
		description_in.size_value.x		= 1.0f;
		description_in.flow				= ui::flow_e::column;
		description_in.child_clip_mode	= ui::clip_mode_e::scissor_rect;
		tree.set_custom_solve(_description, solve_description, this);
		_description_scrollbar.init(ui, {.target = _description, .axes = editor_scrollbar_axis_y});

		_container = ui.allocate_widget();
		ui.set_widget_debug_name(_container, "modal_container");
		tree.attach(_window, _container);

		ui::layout_in_t& container_in = tree.in(_container);
		container_in.pos_mode_x		  = ui::pos_mode_e::relative_in_parent;
		container_in.pos_mode_y		  = ui::pos_mode_e::flow;
		container_in.pos_value.x	  = 0.0f;
		container_in.size_mode_x	  = ui::axis_mode_e::parent_relative;
		container_in.size_mode_y	  = ui::axis_mode_e::sum_children;
		container_in.size_value.x	  = 1.0f;
		container_in.flow			  = ui::flow_e::column;
		container_in.child_spacing	  = theme.item_spacing;

		_button_row = ui.allocate_widget();
		ui.set_widget_debug_name(_button_row, "modal_button_row");
		tree.attach(_window, _button_row);

		ui::layout_in_t& button_row_in = tree.in(_button_row);
		button_row_in.pos_mode_x	   = ui::pos_mode_e::relative_in_parent;
		button_row_in.pos_value.x	   = 1.0f;
		button_row_in.anchor_x		   = ui::anchor_e::end;
		button_row_in.size_mode_x	   = ui::axis_mode_e::sum_children;
		button_row_in.size_mode_y	   = ui::axis_mode_e::max_children;
		button_row_in.flow			   = ui::flow_e::row;
		button_row_in.child_spacing	   = theme.margin_horizontal;
		button_row_in.child_margins	   = {theme.outline_thickness, theme.outline_thickness, theme.outline_thickness, theme.outline_thickness};

		ui::listener_bundle_t button_listener = {};
		button_listener.user_data			  = this;
		button_listener.on_click			  = handle_button_click;

		_copy_button = new editor_widget_button_t();
		_copy_button->init(ui, _button_row, {.text = "Copy", .width = {.mode = editor_widget_width_e::fixed, .value = theme.item_width}, .height = theme.action_button_height});
		ui.set_widget_debug_name(_copy_button->get_root(), "modal_copy_button");
		ui.get_input().set_listener(_copy_button->get_root(), button_listener);

		for (u32 i = 0; i < MAX_BUTTONS; ++i)
		{
			_button_widgets[i] = new editor_widget_button_t();
			_button_widgets[i]->init(ui, _button_row, {.width = {.mode = editor_widget_width_e::fixed, .value = theme.item_width}, .height = theme.action_button_height});
			ui.set_widget_debug_name(_button_widgets[i]->get_root(), "modal_button");
			ui.get_input().set_listener(_button_widgets[i]->get_root(), button_listener);
		}

		s_controllers[s_controller_count++] = this;
		set_visible(false);
	}

	void editor_modal_controller_t::uninit()
	{
		if (_visible)
			close_modal();
		else
			close_content();

		_description_scrollbar.uninit();
		_copy_button->uninit();
		delete _copy_button;
		_copy_button = nullptr;

		for (u32 i = 0; i < MAX_BUTTONS; ++i)
		{
			_button_widgets[i]->uninit();
			delete _button_widgets[i];
			_button_widgets[i] = nullptr;
			_buttons[i]		   = {};
		}

		_ui->deallocate_widget(_foreground);

		for (u32 i = 0; i < s_controller_count; ++i)
		{
			if (s_controllers[i] == this)
			{
				s_controllers[i]					  = s_controllers[s_controller_count - 1];
				s_controllers[s_controller_count - 1] = nullptr;
				s_controller_count--;
				break;
			}
		}

		_body_text.resize(0);
		_wrap_width			   = 0.0f;
		_ui					   = nullptr;
		_foreground			   = NULL_WIDGET;
		_window				   = NULL_WIDGET;
		_title				   = NULL_WIDGET;
		_description		   = NULL_WIDGET;
		_container			   = NULL_WIDGET;
		_button_row			   = NULL_WIDGET;
		_target_frame_width_px = DEFAULT_FRAME_WIDTH_PX;
		_copy_feedback_timer   = 0.0f;
		_button_count		   = 0;
		_buttons_visible	   = false;
		_copy_button_visible   = false;
		_visible			   = false;
	}

	void editor_modal_controller_t::request_modal(const editor_modal_desc_t& desc)
	{
		BRC_ASSERT(desc.button_count <= MAX_BUTTONS);
		BRC_ASSERT(desc.button_count == 0 || desc.buttons != nullptr);

		_ui->get_input().set_focus_scope(_window);
		close_content();

		_button_count		 = desc.button_count;
		_buttons_visible	 = desc.button_count != 0;
		_copy_button_visible = desc.show_copy_button;
		_copy_feedback_timer = 0.0f;
		_copy_button->set_text("Copy");

		for (u32 i = 0; i < MAX_BUTTONS; ++i)
			_buttons[i] = i < desc.button_count ? desc.buttons[i] : editor_modal_button_desc_t{};

		const char*	 title_text		  = desc.title != nullptr ? desc.title : "";
		const size_t title_len		  = strlen(title_text);
		const u32	 stored_title_len = title_len > MODAL_TITLE_TEXT_CAPACITY ? MODAL_TITLE_TEXT_CAPACITY : static_cast<u32>(title_len);

		_ui->set_widget_text(_title, title_text, stored_title_len);
		set_body_text(desc.description);
		_ui->get_paint().def(_title).text.color = get_title_color(desc.severity);

		for (u32 i = 0; i < MAX_BUTTONS; ++i)
		{
			const bool visible = _buttons_visible && i < desc.button_count;

			if (visible)
			{
				_button_widgets[i]->set_style(desc.buttons[i].style);
				_button_widgets[i]->set_text(desc.buttons[i].text);
			}
			else
			{
				_button_widgets[i]->set_style(editor_widget_button_style_e::normal);
				_button_widgets[i]->set_text("");
			}
		}

		ui::layout_tree_t& tree		 = _ui->get_tree();
		ui::layout_in_t&   window_in = tree.in(_window);

		if (desc.content != nullptr && desc.content->init != nullptr)
		{
			_content		= *desc.content;
			_content_active = true;

			if (_content.frameless && _content.frame_width_px <= 0.0f)
			{
				_target_frame_width_px			= 0.0f;
				window_in.size_mode_x			= ui::axis_mode_e::max_children;
				window_in.size_value.x			= 0.0f;
				tree.in(_container).size_mode_x = ui::axis_mode_e::max_children;
			}
			else
			{
				_target_frame_width_px			= _content.frame_width_px > 0.0f ? _content.frame_width_px : DEFAULT_FRAME_WIDTH_PX;
				window_in.size_mode_x			= ui::axis_mode_e::fixed;
				window_in.size_value.x			= _target_frame_width_px;
				tree.in(_container).size_mode_x = _content.fill_x ? ui::axis_mode_e::parent_relative : ui::axis_mode_e::max_children;
			}

			if (_content.frameless)
			{
				const editor_theme_t& theme = editor_theme_t::get();
				window_in.child_spacing		= 0.0f;
				window_in.child_margins		= {theme.outline_thickness, theme.outline_thickness, theme.outline_thickness, theme.outline_thickness};
			}

			_content.init(*_ui, _container, _content.user_data);
		}
		else
		{
			_target_frame_width_px			= DEFAULT_FRAME_WIDTH_PX;
			window_in.size_mode_x			= ui::axis_mode_e::fixed;
			window_in.size_value.x			= DEFAULT_FRAME_WIDTH_PX;
			tree.in(_container).size_mode_x = ui::axis_mode_e::parent_relative;
		}

		if (_target_frame_width_px > 0.0f)
			update_window_width();

		set_visible(true);

		if (_buttons_visible && !_content_active)
		{
			u32 focus_index = 0;

			for (u32 i = 0; i < desc.button_count; ++i)
			{
				if (desc.buttons[i].style == editor_widget_button_style_e::accent_subtle)
				{
					focus_index = i;
					break;
				}
			}

			_ui->get_input().set_focus(_button_widgets[focus_index]->get_root(), true);
		}
	}

	void editor_modal_controller_t::set_body_text(const char* text)
	{
		const char* description = text != nullptr ? text : "";
		_description_scrollbar.set_scroll_y_immediate(0.0f);

		if (_body_text == description)
			return;

		_body_text = description;

		ui::layout_tree_t&	  tree	= _ui->get_tree();
		ui::widget_id_t		  block = tree.node(_description).first_child;
		const editor_theme_t& theme = editor_theme_t::get();

		const ui::vg_text_style_t style{
			.font		 = theme.font_default,
			.color		 = theme.color_text0,
			.point_size	 = theme.text_default_px_size,
			.raster_mode = editor_text_rasterization_t::get_rasterization_type(),
			.wrap_width	 = _wrap_width,
		};

		// keep long build logs in separate blocks so only visible blocks submit geometry
		string_view_t remaining = _body_text;

		while (!remaining.empty())
		{
			size_t length = remaining.size();
			size_t skip	  = 0;

			if (length > MODAL_DESCRIPTION_BLOCK_BYTES)
			{
				const string_view_t chunk = remaining.substr(0, MODAL_DESCRIPTION_BLOCK_BYTES + 1);
				size_t				end	  = chunk.find_last_of("\r\n");
				length					  = MODAL_DESCRIPTION_BLOCK_BYTES;

				if (end == string_view_t::npos)
					end = chunk.find_last_of(" \t");

				if (end != string_view_t::npos && end > 0)
				{
					length = end;
					skip   = 1;

					if (remaining[end] == '\n' && remaining[end - 1] == '\r')
					{
						--length;
						++skip;
					}
					else if (remaining[end] == '\r' && end + 1 < remaining.size() && remaining[end + 1] == '\n')
						++skip;
				}
			}

			if (block == NULL_WIDGET)
			{
				block = _ui->allocate_widget();
				_ui->set_widget_debug_name(block, "modal_description_text");
				tree.attach(_description, block);
			}

			_ui->get_paint().set_text(block, remaining.data(), static_cast<u32>(length), style);
			remaining.remove_prefix(length + skip);
			block = tree.node(block).next_sibling;
		}

		while (block != NULL_WIDGET)
		{
			const ui::widget_id_t next = tree.node(block).next_sibling;
			_ui->deallocate_widget(block);
			block = next;
		}
	}

	void editor_modal_controller_t::solve_description(ui::layout_tree_t& tree, ui::widget_id_t id, void* user_data)
	{
		const editor_modal_controller_t& controller = *static_cast<editor_modal_controller_t*>(user_data);
		const ui::layout_in_t&			 window		= tree.in_const(controller._window);
		const f32						 scale		= controller._ui->get_ui_scale();
		const f32						 max_height = tree.out(tree.get_root()).size.y * MODAL_MAX_HEIGHT_RATIO / scale;
		f32								 reserved	= window.child_margins.x + window.child_margins.z + tree.in_const(controller._title).size_value.y + window.child_spacing;

		if (controller._buttons_visible || controller._copy_button_visible)
		{
			const editor_theme_t& theme = editor_theme_t::get();
			reserved += theme.action_button_height + theme.outline_thickness * 2.0f + window.child_spacing;
		}

		if (controller._content_active)
			reserved += tree.out(controller._container).size.y / scale + window.child_spacing;

		f32 height = 0.0f;

		for (ui::widget_id_t block = tree.node(id).first_child; block != NULL_WIDGET; block = tree.node(block).next_sibling)
			height += tree.in_const(block).size_value.y;

		tree.out(id).size.y = math::min(height, math::max(0.0f, max_height - reserved)) * scale;
	}

	void editor_modal_controller_t::close_modal()
	{
		if (!_visible)
			return;

		close_content();
		set_visible(false);
		_ui->get_input().clear_focus_scope();
		set_body_text(nullptr);
		_copy_feedback_timer = 0.0f;
		_copy_button->set_text("Copy");
		_button_count		 = 0;
		_buttons_visible	 = false;
		_copy_button_visible = false;

		for (editor_modal_button_desc_t& button : _buttons)
			button = {};
	}

	editor_modal_controller_t* editor_modal_controller_t::find(ui::ui_context_t& ui)
	{
		for (u32 i = 0; i < s_controller_count; ++i)
		{
			if (s_controllers[i]->_ui == &ui)
				return s_controllers[i];
		}
		return nullptr;
	}

	bool editor_modal_controller_t::is_visible() const
	{
		return _visible;
	}

	void editor_modal_controller_t::set_visible(bool visible)
	{
		ui::layout_tree_t& tree				  = _ui->get_tree();
		const bool		   header_visible	  = visible && (!_content_active || !_content.frameless);
		const bool		   button_row_visible = visible && (_buttons_visible || _copy_button_visible);

		_visible = visible;
		tree.set_visible(_foreground, visible, false);
		tree.set_visible(_title, header_visible, false);
		tree.set_visible(_description, header_visible);
		tree.set_visible(_container, visible && _content_active, false);
		tree.set_visible(_button_row, button_row_visible, false);
		tree.set_visible(_copy_button->get_root(), visible && _copy_button_visible);

		for (u32 i = 0; i < MAX_BUTTONS; ++i)
		{
			const bool button_visible = visible && _buttons_visible && i < _button_count;
			tree.set_visible(_button_widgets[i]->get_root(), button_visible);
		}
	}

	void editor_modal_controller_t::update_window_width()
	{
		ui::layout_tree_t&	   tree			  = _ui->get_tree();
		const f32			   root_width	  = tree.in_const(_ui->get_root()).size_value.x;
		const f32			   margin		  = editor_theme_t::get().margin_horizontal;
		const f32			   viewport_width = root_width / _ui->get_ui_scale();
		const f32			   max_width	  = root_width > 0.0f ? math::max(1.0f, viewport_width - margin * 4.0f) : _target_frame_width_px;
		const f32			   clamped_width  = math::min(_target_frame_width_px, max_width);
		const ui::layout_in_t& window		  = tree.in_const(_window);

		if (window.size_value.x != clamped_width)
			tree.in(_window).size_value.x = clamped_width;

		const f32 wrap_width = math::max(1.0f, clamped_width - window.child_margins.w - window.child_margins.y - margin);

		if (_wrap_width == wrap_width)
			return;

		_wrap_width = wrap_width;

		for (ui::widget_id_t block = tree.node(_description).first_child; block != NULL_WIDGET; block = tree.node(block).next_sibling)
		{
			_ui->get_paint().def(block).text.wrap_width = wrap_width;
			_ui->get_paint().mark_text_layout_dirty(block);
		}
	}

	void editor_modal_controller_t::close_content()
	{
		if (!_content_active)
			return;

		if (_content.uninit != nullptr)
			_content.uninit(_content.user_data);

		_content		= {};
		_content_active = false;

		if (_ui != nullptr && _container != NULL_WIDGET)
		{
			const editor_theme_t& theme		= editor_theme_t::get();
			ui::layout_tree_t&	  tree		= _ui->get_tree();
			ui::layout_in_t&	  window_in = tree.in(_window);

			_target_frame_width_px			= DEFAULT_FRAME_WIDTH_PX;
			window_in.size_mode_x			= ui::axis_mode_e::fixed;
			window_in.size_value.x			= DEFAULT_FRAME_WIDTH_PX;
			window_in.child_spacing			= theme.margin_vertical * 2.0f;
			window_in.child_margins			= {theme.margin_vertical * 4.0f, theme.margin_horizontal * 3.0f, theme.margin_vertical * 3.0f, theme.margin_horizontal * 3.0f};
			tree.in(_container).size_mode_x = ui::axis_mode_e::parent_relative;
		}
	}

	void editor_modal_controller_t::on_button_click(ui::widget_id_t id, ui::mouse_button_e btn)
	{
		if (btn != ui::mouse_button_e::left)
			return;

		if (id == _copy_button->get_root())
		{
			process_t::push_clipboard(_body_text.c_str());
			_copy_feedback_timer = MODAL_COPIED_FEEDBACK_SECS;
			_copy_button->set_text("Copied");
			return;
		}

		const u32				   index  = find_button_index(id);
		editor_modal_button_desc_t button = _buttons[index];
		close_modal();

		if (button.callback)
			button.callback(button.user_data);
	}

	u32 editor_modal_controller_t::find_button_index(ui::widget_id_t id) const
	{
		for (u32 i = 0; i < _button_count; ++i)
		{
			if (_button_widgets[i]->get_root() == id)
				return i;
		}
		BRC_ASSERT(false);
		return 0;
	}
}
