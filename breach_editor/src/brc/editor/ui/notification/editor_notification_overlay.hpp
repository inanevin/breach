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

#include <brc/core/runtime/ui/ui_common.hpp>

namespace brc::ui
{
	class ui_context_t;
}

namespace brc
{
	using editor_notification_overlay_tick_fn = void (*)(f32 dt_seconds, void* user_data);

	class BRC_EDITOR_API editor_notification_overlay_t final
	{
	public:
		editor_notification_overlay_t()													   = default;
		~editor_notification_overlay_t()												   = default;
		editor_notification_overlay_t(const editor_notification_overlay_t&)				   = delete;
		editor_notification_overlay_t& operator=(const editor_notification_overlay_t&)	   = delete;
		editor_notification_overlay_t(editor_notification_overlay_t&&) noexcept			   = default;
		editor_notification_overlay_t& operator=(editor_notification_overlay_t&&) noexcept = default;

		// -----------------------------------------------------------------------------
		// lifetime
		// -----------------------------------------------------------------------------

		void init(ui::ui_context_t& ui);
		void uninit();

		// -----------------------------------------------------------------------------
		// impl
		// -----------------------------------------------------------------------------

		void set_tick_callback(editor_notification_overlay_tick_fn fn, void* user_data);

		// -----------------------------------------------------------------------------
		// accessors
		// -----------------------------------------------------------------------------

		inline ui::ui_context_t* get_ui() const
		{
			return _ui;
		}

		inline ui::widget_id_t get_root() const
		{
			return _foreground;
		}

		inline ui::widget_id_t get_stack_root() const
		{
			return _stack;
		}

	private:
		static void on_pre_layout_tick(ui::ui_context_t& ui, ui::widget_id_t id, f32 dt_seconds, void* user_data);

	private:
		ui::ui_context_t*					_ui				= nullptr;
		editor_notification_overlay_tick_fn _tick_fn		= nullptr;
		void*								_tick_user_data = nullptr;
		ui::widget_id_t						_foreground		= NULL_WIDGET;
		ui::widget_id_t						_column			= NULL_WIDGET;
		ui::widget_id_t						_stack			= NULL_WIDGET;
	};
}
