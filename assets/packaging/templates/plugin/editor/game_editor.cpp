#include "editor/game_editor.hpp"
#include "editor/game_editor_example_panel.hpp"

#include <brc/editor/ui/panels/editor_panel_registry.hpp>

namespace game
{
	void game_editor_t::init()
	{
		// Register custom dockable panels into the editor's View -> Panels menu.
		// Using dropdown placement with menu_category = "Game" places this under View -> Panels -> Game -> Example Panel.
		brc::editor_panel_registry_t::get().register_descriptor({
			.create_fn		= [](void* user_data) -> brc::editor_panel_t* { return new game_editor_example_panel_t(); },
			.destroy_fn		= [](brc::editor_panel_t* panel, void* user_data) { delete panel; },
			.type_id		= game_editor_example_panel_t::PANEL_TYPE_ID,
			.menu_order		= 0,
			.display_name	= "Example Panel",
			.menu_category	= "Game",
			.menu_placement = brc::editor_panel_menu_placement_e::dropdown,
		});
	}

	void game_editor_t::uninit()
	{
		// Always unregister plugin panels on unload so hot-reload can snapshot, close, and restore them safely.
		brc::editor_panel_registry_t::get().unregister_descriptor(game_editor_example_panel_t::PANEL_TYPE_ID);
	}

	void game_editor_t::tick(brc::world_t& world, f32 dt)
	{
		// Add edit-time debug draw overlays, gizmo helpers, or world inspection logic here.
	}
}
