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

#include "editor/ui/editor_modal_controller.hpp"
#include <brc/core/data/string.hpp>
#include <brc/core/data/vector.hpp>

namespace brc
{
	class BRC_EDITOR_API editor_modal_assets_override_t final
	{
	public:
		editor_modal_assets_override_t()													 = default;
		~editor_modal_assets_override_t()													 = default;
		editor_modal_assets_override_t(const editor_modal_assets_override_t&)				 = delete;
		editor_modal_assets_override_t& operator=(const editor_modal_assets_override_t&)	 = delete;
		editor_modal_assets_override_t(editor_modal_assets_override_t&&) noexcept			 = default;
		editor_modal_assets_override_t& operator=(editor_modal_assets_override_t&&) noexcept = default;

		void						set_rows(const char* const* rows, u16 row_count);
		void						init(ui::ui_context_t& ui, ui::widget_id_t parent);
		void						uninit();
		editor_modal_content_desc_t get_content_desc();

	private:
		static void init_content(ui::ui_context_t& ui, ui::widget_id_t parent, void* user_data);
		static void uninit_content(void* user_data);

	private:
		vector_t<string_t>		  _rows		   = {};
		vector_t<ui::widget_id_t> _row_widgets = {};
		ui::ui_context_t*		  _ui		   = nullptr;
		ui::widget_id_t			  _root		   = NULL_WIDGET;
	};
}
