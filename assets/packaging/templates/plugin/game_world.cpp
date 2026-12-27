#include "game_world.hpp"

#include <brc/core/input/input_common.hpp>
#include <brc/core/input/input_mappings.hpp>
#include <brc/core/runtime/world/world.hpp>
#include <brc/core/runtime/world/world_config.hpp>

namespace game
{
	bool game_world_t::get_world_config(brc::world_config_type_e type, brc::vec2u16_t render_resolution, brc::world_config_t& config)
	{
		return true;
	}

	void game_world_t::begin_play(brc::world_t& world)
	{
	}

	void game_world_t::end_play(brc::world_t& world)
	{
	}

	void game_world_t::tick_logic(brc::world_t& world, f32 dt)
	{
	}

	void game_world_t::tick_post_physics(brc::world_t& world, f32 dt)
	{
	}

	void game_world_t::tick_post_animation(brc::world_t& world, f32 dt)
	{
	}

	void game_world_t::tick_post(brc::world_t& world, f32 dt)
	{
	}

	void game_world_t::update(brc::world_t& world)
	{
	}

	void game_world_t::key_event(brc::world_t& world, brc::input_code_e key, u16 scan_code, brc::input_action_e action)
	{
	}

	void game_world_t::mouse_button_event(brc::world_t& world, brc::input_code_e button, brc::input_action_e action, f32 position_x, f32 position_y)
	{
	}

	void game_world_t::mouse_move_event(brc::world_t& world, f32 position_x, f32 position_y, f32 delta_x, f32 delta_y)
	{
	}

	void game_world_t::mouse_wheel_event(brc::world_t& world, f32 position_x, f32 position_y, f32 delta)
	{
	}

	void game_world_t::focus_event(brc::world_t& world, bool focused)
	{
	}

	void game_world_t::physics_contact(brc::world_t& world, const brc::physics_contact_event_t& contact)
	{
	}

	void game_world_t::animation_event(brc::world_t& world, brc::entity_id_t entity, brc::sid_t event)
	{
	}

	void game_world_t::sequence_started(brc::world_t& world, brc::entity_id_t entity)
	{
	}

	void game_world_t::sequence_finished(brc::world_t& world, brc::entity_id_t entity)
	{
	}

	void game_world_t::sequence_event(brc::world_t& world, brc::entity_id_t entity, const brc::sequence_event_t& event)
	{
	}

	void game_world_t::canvas_event(brc::world_t& world, const brc::canvas_event_t& event)
	{
	}
}
