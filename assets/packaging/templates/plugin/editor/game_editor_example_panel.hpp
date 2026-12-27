#pragma once

#include <brc/core/common/hashing.hpp>
#include <brc/core/runtime/ui/input/input_router.hpp>
#include <brc/editor/ui/panels/editor_panel.hpp>
#include <brc/editor/ui/widgets/editor_widget_button.hpp>

namespace game
{
	/// <summary>
	/// Example custom dockable editor panel registered under <c>View -&gt; Panels -&gt; Game -&gt; Example Panel</c>.
	/// Demonstrates subclassing <see cref="brc::editor_panel_t"/>, styling with <see cref="brc::editor_theme_t"/>,
	/// and handling widget click events. Automatically preserved across plugin hot-reloads when registered in
	/// <see cref="game_editor_t::init"/> and unregistered in <see cref="game_editor_t::uninit"/>.
	/// </summary>
	class game_editor_example_panel_t final : public brc::editor_panel_t
	{
	public:
		static inline constexpr brc::sid_t PANEL_TYPE_ID = brc::hashing_t::to_sid("game::example_panel");

		game_editor_example_panel_t()  = default;
		~game_editor_example_panel_t() = default;

		/// <summary>Builds the panel's widget hierarchy under <paramref name="parent"/>.</summary>
		void init(brc::ui::ui_context_t& ui, brc::ui::widget_id_t parent) override;

		/// <summary>Releases child widgets owned by this panel before tearing down the base panel root.</summary>
		void uninit() override;

	private:
		static void on_button_clicked(brc::ui::input_router_t& router, brc::ui::widget_id_t id, const brc::vec2f_t& pos, brc::ui::mouse_button_e btn, void* user_data);

		void update_label();

		brc::editor_widget_button_t _button		 = {};
		brc::ui::widget_id_t		_label		 = NULL_WIDGET;
		u32							_click_count = 0;
	};
}
