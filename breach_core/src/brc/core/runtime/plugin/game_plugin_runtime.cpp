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
#include "game_plugin_runtime.hpp"
#include "core/data/string_view.hpp"
#include "core/io/assert.hpp"
#include "core/io/log.hpp"
#include "core/memory/memory.hpp"
#include "core/platform/process.hpp"
#include "core/reflection/plugin_type_schema.hpp"
#include "core/runtime/stock_world_renderer/stock_world_renderer.hpp"
#include "core/runtime/engine/engine_runtime.hpp"
#include "core/runtime/world/world_config.hpp"

namespace brc
{
	game_plugin_runtime_t::game_plugin_runtime_t() = default;

	game_plugin_runtime_t::~game_plugin_runtime_t() = default;

	bool game_plugin_runtime_t::load(const char* path, string_t& diagnostics)
	{
		BRC_ASSERT(_library == nullptr);

		const game_plugin_stage_result_e result = stage(path, game_plugin_target_e::packaged, diagnostics);

		if (result != game_plugin_stage_result_e::ready)
			return false;

		return activate_staged(diagnostics);
	}

	game_plugin_stage_result_e game_plugin_runtime_t::stage(const char* path, game_plugin_target_e target, string_t& diagnostics)
	{
		if (_staged_library != nullptr)
		{
			const bool discarded = discard_staged(diagnostics);

			if (!discarded)
				return game_plugin_stage_result_e::failed;
		}

		BRC_ASSERT(_playing_world_count == 0);

		void* const library = process_t::load_library(path, diagnostics);

		if (library == nullptr)
			return game_plugin_stage_result_e::failed;

		_staged_library = library;
		diagnostics.resize(0);

		const game_plugin_entry_fn		   entry	  = reinterpret_cast<game_plugin_entry_fn>(process_t::get_library_symbol(library, "brc_get_game_plugin", diagnostics));
		const game_plugin_descriptor_t*	   descriptor = entry != nullptr ? entry() : nullptr;
		constexpr game_plugin_descriptor_t expected	  = {};
		game_plugin_callbacks_t			   callbacks  = {};
		game_plugin_stage_result_e		   result	  = game_plugin_stage_result_e::incompatible;

		if (descriptor == nullptr)
			diagnostics = "Missing SDK game plugin entry. Build with the current Breach SDK. " + diagnostics;
		else if (descriptor->api_version != expected.api_version || descriptor->abi_version != expected.abi_version)
		{
			diagnostics =
				"Game plugin API " + std::to_string(descriptor->api_version) + ", ABI " + std::to_string(descriptor->abi_version) + " does not match engine API " + std::to_string(expected.api_version) + ", ABI " + std::to_string(expected.abi_version) + ".";
		}
		else if (descriptor->callbacks_size != expected.callbacks_size)
			diagnostics = "Game plugin callback table size differs from the engine SDK.";
#ifdef BRC_COMPILER_MSVC
		else if (descriptor->iterator_debug_level != expected.iterator_debug_level)
			diagnostics = "Game plugin _ITERATOR_DEBUG_LEVEL differs from the engine SDK.";
		else if (descriptor->dynamic_crt != expected.dynamic_crt || descriptor->debug_crt != expected.debug_crt)
			diagnostics = "Game plugin C++ runtime library differs from the engine SDK.";
#endif
		else if (descriptor->configuration == nullptr || string_view_t(descriptor->configuration) != expected.configuration)
			diagnostics = "Game plugin must use the " + string_t(expected.configuration) + " engine configuration.";
		else if (descriptor->editor != (target == game_plugin_target_e::editor))
			diagnostics = descriptor->editor ? "Expected a packaged game plugin, found an editor plugin." : "Expected an editor game plugin, found a packaged plugin.";
		else if (descriptor->register_callbacks == nullptr)
			diagnostics = "Game plugin is missing the SDK callback registration function.";
		else
		{
			descriptor->register_callbacks(callbacks);
			const char* missing = nullptr;

			if (callbacks.load == nullptr)
				missing = "load";
			else if (callbacks.unload == nullptr)
				missing = "unload";
			else if (callbacks.create_world_renderer != nullptr && callbacks.destroy_world_renderer == nullptr)
				missing = "destroy_world_renderer";
			else if (callbacks.destroy_world_renderer != nullptr && callbacks.create_world_renderer == nullptr)
				missing = "create_world_renderer";

			if (missing == nullptr)
				result = game_plugin_stage_result_e::ready;
			else
			{
				result		= game_plugin_stage_result_e::failed;
				diagnostics = "Missing required game callback '" + string_t(missing) + "'. Bind it in game::register_callbacks in Source/game_plugin.cpp.";
			}
		}

		if (result != game_plugin_stage_result_e::ready)
		{
			BRC_ERR("{0} DLL: {1}", diagnostics, path);
			string_t unload_diagnostics = {};

			if (!discard_staged(unload_diagnostics))
			{
				diagnostics += "\n" + unload_diagnostics;
				return game_plugin_stage_result_e::failed;
			}

			return result;
		}

		_staged_callbacks = callbacks;
		_staged_path	  = path;
		_staged_schema.reset(new plugin_type_schema_t());

		if (callbacks.register_types != nullptr)
			callbacks.register_types(*_staged_schema);

		if (!_staged_schema->validate(diagnostics))
		{
			string_t unload_diagnostics = {};

			if (!discard_staged(unload_diagnostics))
				diagnostics += "\n" + unload_diagnostics;

			return game_plugin_stage_result_e::failed;
		}

		return game_plugin_stage_result_e::ready;
	}

	bool game_plugin_runtime_t::discard_staged(string_t& diagnostics)
	{
		BRC_ASSERT(_staged_library != nullptr);

		if (!process_t::unload_library(_staged_library, diagnostics))
			return false;

		_staged_library	  = nullptr;
		_staged_callbacks = {};
		_staged_schema.reset();
		_staged_path.resize(0);

		return true;
	}

	bool game_plugin_runtime_t::activate_staged(string_t& diagnostics, game_plugin_activated_fn activated)
	{
		BRC_ASSERT(_staged_library != nullptr);
		BRC_ASSERT(_playing_world_count == 0);

		const plugin_type_schema_t		 empty_schema	 = {};
		const plugin_type_schema_t&		 previous_schema = _schema ? *_schema : empty_schema;
		const plugin_type_schema_delta_t delta			 = previous_schema.compare(*_staged_schema);

		if (_library != nullptr && !deactivate(diagnostics))
			return false;

		unique_t<plugin_type_schema_t> previous = std::move(_schema);
		_schema									= std::move(_staged_schema);
		_library								= std::exchange(_staged_library, nullptr);
		_callbacks								= std::exchange(_staged_callbacks, {});
		_path									= std::move(_staged_path);
		_schema->register_reflection_types();

		if (activated != nullptr)
			activated(previous_schema, *_schema, delta);

		_callbacks.load();

		BRC_INFO("loaded game plugin: {0}. Types: {1} added, {2} removed, {3} migrated.", _path, delta.added.size(), delta.removed.size(), delta.layout_changed.size());

		return true;
	}

	bool game_plugin_runtime_t::deactivate(string_t& diagnostics)
	{
		BRC_ASSERT(_library != nullptr && _playing_world_count == 0 && _world_renderer_count == 0);

		_callbacks.unload();
		reflection_registry_t::get().remove_plugin_types();

		if (!process_t::unload_library(_library, diagnostics))
		{
			_schema->register_reflection_types();
			_callbacks.load();

			return false;
		}

		_library   = nullptr;
		_callbacks = {};

		return true;
	}

	bool game_plugin_runtime_t::unload(string_t& diagnostics)
	{
		BRC_ASSERT(_schema != nullptr);

		if (_staged_library != nullptr && !discard_staged(diagnostics))
			return false;

		if (_library != nullptr && !deactivate(diagnostics))
			return false;

		BRC_INFO("unloaded game plugin: {0}", _path);
		_schema.reset();
		_path.resize(0);

		return true;
	}

	world_config_t game_plugin_runtime_t::get_world_config(world_config_type_e type, vec2u16_t render_resolution) const
	{
		BRC_ASSERT(type == world_config_type_e::main || type == world_config_type_e::preview);

		const world_config_t defaults{
			.world			= type == world_config_type_e::main ? world_init_config_t::make_main(render_resolution) : world_init_config_t::make_preview(render_resolution),
			.render_context = type == world_config_type_e::main ? world_render_context_config_t::make_main(render_resolution) : world_render_context_config_t::make_preview(render_resolution),
		};

		return get_world_config(type, defaults);
	}

	world_config_t game_plugin_runtime_t::get_world_config(world_config_type_e type, const world_config_t& defaults) const
	{
		BRC_ASSERT(type == world_config_type_e::main || type == world_config_type_e::preview);
		BRC_ASSERT(defaults.world.render_resolution == defaults.render_context.size);

		world_config_t				 config	  = defaults;
		const project_settings_t&	 settings = engine_runtime_t::get().get_project_settings();
		const world_physics_config_t physics  = settings.physics.make_runtime_config(settings.gameplay.world_physics_rate, settings.gameplay.max_sim_steps);

		config.render_context.record_timings = type == world_config_type_e::main;

		BRC_MEMCPY(config.world.physics.collision_masks, physics.collision_masks, sizeof(physics.collision_masks));
		config.world.physics.active_collision_layers					= physics.active_collision_layers;
		config.world.physics.physics_rate								= physics.physics_rate;
		config.world.physics.max_sub_steps								= physics.max_sub_steps;
		config.world.physics.kinematic_sensors_collide_with_non_dynamic = physics.kinematic_sensors_collide_with_non_dynamic;

		if (type == world_config_type_e::main)
			config.render_context.gi = settings.rendering.gi;

		if (_callbacks.get_world_config == nullptr)
			return config;

		world_config_t plugin_config = config;
		const bool	   configured	 = _callbacks.get_world_config(type, config.world.render_resolution, plugin_config);

		if (!configured)
			return config;

		BRC_ASSERT(plugin_config.world.render_resolution == plugin_config.render_context.size);

		plugin_config.render_context.record_timings = type == world_config_type_e::main;
		return plugin_config;
	}

	world_renderer_t* game_plugin_runtime_t::create_world_renderer(world_t& world)
	{
		world_renderer_t* renderer = _callbacks.create_world_renderer != nullptr ? _callbacks.create_world_renderer(world) : new stock_world_renderer_t();

		if (renderer == nullptr)
		{
			BRC_ERR("failed to create the game world renderer");
			return nullptr;
		}

		++_world_renderer_count;

		return renderer;
	}

	void game_plugin_runtime_t::destroy_world_renderer(world_renderer_t* renderer)
	{
		BRC_ASSERT(_world_renderer_count != 0);

		if (_callbacks.destroy_world_renderer != nullptr)
			_callbacks.destroy_world_renderer(renderer);
		else
			delete renderer;

		--_world_renderer_count;
	}

	void game_plugin_runtime_t::begin_play(world_t& world)
	{
		++_playing_world_count;

		if (_callbacks.begin_play != nullptr)
			_callbacks.begin_play(world);
	}

	void game_plugin_runtime_t::end_play(world_t& world)
	{
		BRC_ASSERT(_playing_world_count != 0);

		if (_callbacks.end_play != nullptr)
			_callbacks.end_play(world);

		--_playing_world_count;
	}

	void game_plugin_runtime_t::editor_tick(world_t& world, f32 dt)
	{
		if (_callbacks.editor_tick != nullptr)
			_callbacks.editor_tick(world, dt);
	}

	void game_plugin_runtime_t::tick_logic(world_t& world, f32 dt)
	{
		if (_callbacks.tick_logic != nullptr)
			_callbacks.tick_logic(world, dt);
	}

	void game_plugin_runtime_t::tick_post_physics(world_t& world, f32 dt)
	{
		if (_callbacks.tick_post_physics != nullptr)
			_callbacks.tick_post_physics(world, dt);
	}

	void game_plugin_runtime_t::tick_post_animation(world_t& world, f32 dt)
	{
		if (_callbacks.tick_post_animation != nullptr)
			_callbacks.tick_post_animation(world, dt);
	}

	void game_plugin_runtime_t::tick_post(world_t& world, f32 dt)
	{
		if (_callbacks.tick_post != nullptr)
			_callbacks.tick_post(world, dt);
	}

	void game_plugin_runtime_t::update(world_t& world)
	{
		if (_callbacks.update != nullptr)
			_callbacks.update(world);
	}

	void game_plugin_runtime_t::key_event(world_t& world, input_code_e key, u16 scan_code, input_action_e action)
	{
		if (_callbacks.key_event != nullptr)
			_callbacks.key_event(world, key, scan_code, action);
	}

	void game_plugin_runtime_t::mouse_button_event(world_t& world, input_code_e button, input_action_e action, f32 position_x, f32 position_y)
	{
		if (_callbacks.mouse_button_event != nullptr)
			_callbacks.mouse_button_event(world, button, action, position_x, position_y);
	}

	void game_plugin_runtime_t::mouse_move_event(world_t& world, f32 position_x, f32 position_y, f32 delta_x, f32 delta_y)
	{
		if (_callbacks.mouse_move_event != nullptr)
			_callbacks.mouse_move_event(world, position_x, position_y, delta_x, delta_y);
	}

	void game_plugin_runtime_t::mouse_wheel_event(world_t& world, f32 position_x, f32 position_y, f32 delta)
	{
		if (_callbacks.mouse_wheel_event != nullptr)
			_callbacks.mouse_wheel_event(world, position_x, position_y, delta);
	}

	void game_plugin_runtime_t::focus_event(world_t& world, bool focused)
	{
		if (_callbacks.focus_event != nullptr)
			_callbacks.focus_event(world, focused);
	}

	void game_plugin_runtime_t::physics_contact(world_t& world, const physics_contact_event_t& contact)
	{
		if (_callbacks.physics_contact != nullptr)
			_callbacks.physics_contact(world, contact);
	}

	void game_plugin_runtime_t::animation_event(world_t& world, entity_id_t entity, sid_t event)
	{
		if (_callbacks.animation_event != nullptr)
			_callbacks.animation_event(world, entity, event);
	}

	void game_plugin_runtime_t::sequence_started(world_t& world, entity_id_t entity)
	{
		if (_callbacks.sequence_started != nullptr)
			_callbacks.sequence_started(world, entity);
	}

	void game_plugin_runtime_t::sequence_finished(world_t& world, entity_id_t entity)
	{
		if (_callbacks.sequence_finished != nullptr)
			_callbacks.sequence_finished(world, entity);
	}

	void game_plugin_runtime_t::sequence_event(world_t& world, entity_id_t entity, const sequence_event_t& event)
	{
		if (_callbacks.sequence_event != nullptr)
			_callbacks.sequence_event(world, entity, event);
	}

	void game_plugin_runtime_t::canvas_event(world_t& world, const canvas_event_t& event)
	{
		if (_callbacks.canvas_event != nullptr)
			_callbacks.canvas_event(world, event);
	}
}
