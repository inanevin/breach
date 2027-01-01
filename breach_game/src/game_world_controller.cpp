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

#include "game_world_controller.hpp"

#include <brc/core/common/hashing.hpp>
#include <brc/core/data/ostream.hpp>
#include <brc/core/gfx/backend/backend.hpp>
#include <brc/core/gfx/util/render_util.hpp>
#include <brc/core/io/assert.hpp>
#include <brc/core/io/log.hpp>
#include <brc/core/platform/common_window.hpp>
#include <brc/core/platform/time.hpp>
#include <brc/core/runtime/project/project_package_meta.hpp>
#include <brc/core/runtime/engine/engine_runtime.hpp>
#include <brc/core/runtime/engine/engine_threads.hpp>
#include <brc/core/runtime/project/project_settings.hpp>
#include <brc/core/runtime/plugin/game_plugin_runtime.hpp>
#include <brc/core/runtime/world_renderer/world_renderer_view.hpp>
#include <brc/core/runtime/world_renderer/world_renderer_camera.hpp>
#include <brc/core/runtime/world_renderer/world_renderer_snapshot_timing.hpp>
#include <brc/core/runtime/resources/world_cook.hpp>
#include <brc/core/runtime/resources/resource_manager.hpp>
#include <brc/core/runtime/world/world_config.hpp>
#include <brc/core/data/istream.hpp>
#include <tracy/Tracy.hpp>

namespace brc
{
	bool game_world_controller_t::init(const window_runtime_t& window, const project_package_meta_t& package_meta)
	{
		BRC_ASSERT(!_initialized);

		const vec2u16_t native_size = render_util_t::get_scaled_world_resolution(window.size, 1.0f);
		world_config_t	config		= game_plugin_runtime_t::get().get_world_config(world_config_type_e::main, native_size);
		const bool		fixed_size	= config.world.render_resolution != native_size;
		render_util_t::ensure_world_resolution(config.world.render_resolution);
		config.render_context.size = config.world.render_resolution;

		_main_world.init(config.world);
		_world_renderer = game_plugin_runtime_t::get().create_world_renderer(_main_world);

		if (_world_renderer == nullptr)
		{
			_main_world.uninit();
			return false;
		}

		_world_renderer->init(config.render_context, config.world.debug_draw);

		world_screen_t& screen		= _main_world.get_screen();
		const vec2u16_t render_size = get_render_resolution();

		if (fixed_size)
			screen.request_render_resolution(config.world.render_resolution);

		screen.set_viewport(render_util_t::get_fitted_viewport(render_size, window.size), render_size, window.monitor_info.dpi_scale);
		_package_meta = &package_meta;

		_previous_time_us = time_t::get_cpu_microseconds();
		_accumulator_us	  = 0;

		_initialized = true;

		if (!load_world(package_meta.main_world.sid))
		{
			uninit();
			return false;
		}

		return true;
	}

	void game_world_controller_t::uninit()
	{
		BRC_ASSERT(_initialized);
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING());

		if (_main_world.is_playing())
			_main_world.end_play();

		_world_renderer->uninit();
		game_plugin_runtime_t::get().destroy_world_renderer(_world_renderer);
		_world_renderer = nullptr;

		_main_world.uninit();

		_package_meta	  = nullptr;
		_previous_time_us = 0;
		_accumulator_us	  = 0;
		_initialized	  = false;
	}

	void game_world_controller_t::tick()
	{
		ZoneScoped;

		BRC_ASSERT(_initialized);

		const project_settings_t& settings = engine_runtime_t::get().get_project_settings();
		const i64				  now	   = time_t::get_cpu_microseconds();
		const i64				  delta_us = now - _previous_time_us;
		const i64				  fixed_us = settings.world_tick_rate == 0 ? 0 : 1000000 / static_cast<i64>(settings.world_tick_rate);
		u32						  steps	   = 0;

		_previous_time_us = now;

		if (fixed_us > 0)
		{
			_accumulator_us += delta_us;

			const f32 dt_seconds = 1.0f / static_cast<f32>(settings.world_tick_rate);

			while (_accumulator_us >= fixed_us && steps < settings.max_sim_steps)
			{
				_accumulator_us -= fixed_us;

				_main_world.get_debug_draw().begin_frame();
				_main_world.tick_logic(dt_seconds);
				_main_world.update_world_transforms_for_tick();
				_main_world.tick_physics(dt_seconds);
				_main_world.update_world_transforms();
				_main_world.tick_animation_logic(dt_seconds);
				_main_world.update_world_transforms();
				update_screen_camera();
				_main_world.tick_post(dt_seconds);

				++steps;
			}
		}
		else
			_accumulator_us = 0;

		if (steps == 0)
		{
			_main_world.update_world_transforms();
			update_screen_camera();
		}

		_main_world.update();

		if (steps != 0)
			_main_world.get_debug_draw().draw_missing_resources(_main_world, _main_world.collect_missing_resources());

		if (steps != 0 && _main_world.get_stats_debug_type() != world_stats_debug_type_e::none)
			_main_world.draw_stats(TO_SIDC("editor/templates/fonts/IBMPlexMono-Regular.ttf"));

		resource_manager_t::get().flush_material_updates();

		produce_snapshot({.last_fixed_step_us = now - _accumulator_us, .fixed_step_us = fixed_us});
	}

	void game_world_controller_t::resize(vec2u16_t render_resolution)
	{
		BRC_ASSERT(_initialized);
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING());

		if (_world_renderer->get_size() == render_resolution)
			return;

		_world_renderer->resize(render_resolution);
		_main_world.get_screen().set_render_size(get_render_resolution());
		update_screen_camera();
	}

	bool game_world_controller_t::load_world(sid_t world)
	{
		BRC_ASSERT(_initialized);
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING());

		const world_meta_t* selected_world = nullptr;

		for (const world_meta_t& world_meta : _package_meta->worlds)
		{
			if (world_meta.sid != world)
				continue;

			selected_world = &world_meta;
			break;
		}

		if (selected_world == nullptr)
		{
			BRC_ERR("requested world is not included in the project package: {0}", world);
			return false;
		}

		ostream_t world_source = {};

		if (!engine_runtime_t::get().get_resource_file_system().read_resource(world, 0, 0, world_source))
		{
			BRC_ERR("failed to read the packaged world: {0}", world);
			return false;
		}

		istream_t stream = {world_source.get_raw(), world_source.get_size()};

		if (_main_world.is_playing())
			_main_world.end_play();

		_main_world.reset_world_state();

		if (!world_cooker_t::world_from_stream(_main_world, stream))
		{
			BRC_ERR("failed to deserialize packaged world: {0}", world);
			return false;
		}

		_main_world.set_world_name(selected_world->name_hash);
		_main_world.update_world_transforms();
		update_screen_camera();
		_main_world.begin_play();
		_main_world.update();

		_previous_time_us = time_t::get_cpu_microseconds();
		_accumulator_us	  = 0;

		resource_manager_t::get().flush_material_updates();

		produce_snapshot({});

		return true;
	}

	bool game_world_controller_t::load_world_by_name_hash(sid_t name_hash)
	{
		BRC_ASSERT(_initialized);

		for (const world_meta_t& world : _package_meta->worlds)
		{
			if (world.name_hash == name_hash)
				return load_world(world.sid);
		}

		BRC_ERR("requested world name is not included in the project package: {0}", name_hash);
		return false;
	}

	bool game_world_controller_t::acquire_render_world()
	{
		ZoneScoped;

		BRC_ASSERT(_initialized);
		BRC_ASSERT(BRC_IS_RENDER_THREAD() || !BRC_IS_RENDER_RUNNING());

		_world_renderer->acquire_snapshot();

		return true;
	}

	bool game_world_controller_t::render_world(gfx_handle_t queue, gfx_handle_t signal, u64 signal_value, u8 frame_index, gpu_index_t global_cbv_index, gfx_handle_t global_layout)
	{
		ZoneScoped;

		BRC_ASSERT(_initialized);
		BRC_ASSERT(BRC_IS_RENDER_THREAD() || !BRC_IS_RENDER_RUNNING());

		const f32 alpha = _world_renderer->get_render_snapshot_timing().calculate_alpha(time_t::get_cpu_microseconds());
		_world_renderer->render_scene(alpha, frame_index, global_cbv_index, global_layout);
		_world_renderer->render_post_process(frame_index, global_cbv_index, global_layout);
		_world_renderer->render_finalize(frame_index, global_cbv_index, global_layout);

		gfx_backend_t::get().queue_signal(queue, &signal, &signal_value, 1);

		return true;
	}

	void game_world_controller_t::update_screen_camera()
	{
		world_renderer_camera_t camera = {};
		world_screen_t&			screen = _main_world.get_screen();

		if (!_main_world.refresh_main_camera(camera))
		{
			screen.clear_camera();
			return;
		}

		world_renderer_view_t view = {};

		_world_renderer->build_render_view(camera, screen.get_render_size(), 1.0f, view);
		screen.update_camera(view);
	}

	void game_world_controller_t::produce_snapshot(const world_renderer_snapshot_timing_t& timing)
	{
		world_renderer_camera_t camera = {};
		_main_world.refresh_main_camera(camera);
		_world_renderer->produce_snapshot(_main_world, engine_runtime_t::get().get_project_settings(), timing, camera);
		_world_renderer->publish_snapshot();
	}
}
