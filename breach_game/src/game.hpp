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

#include "game_renderer.hpp"
#include "game_world_controller.hpp"

#include <brc/core/data/string.hpp>
#include <brc/core/platform/common_window.hpp>
#include <brc/core/runtime/engine/engine_runtime_config.hpp>
#include <brc/core/runtime/project/project_package_meta.hpp>

namespace brc
{
	struct game_config_t
	{
		engine_runtime_config_t engine					= {};
		game_renderer_config_t	renderer				= {};
		size_t					main_frame_budget_bytes = 4ull * 1024ull * 1024ull;
	};

	class game_t final
	{
	public:
		game_t()						 = default;
		~game_t()						 = default;
		game_t(const game_t&)			 = delete;
		game_t& operator=(const game_t&) = delete;

		// -----------------------------------------------------------------------------
		// lifetime
		// -----------------------------------------------------------------------------

		bool init(const game_config_t& config = {});
		void uninit();
		void run();

		// -----------------------------------------------------------------------------
		// accessors
		// -----------------------------------------------------------------------------

		inline const char* get_init_failure_reason() const
		{
			return _init_failure_reason.c_str();
		}

	private:
		static void on_window_event(void* window_handle, const window_event_t& event, void* user_data);

		bool load_package_resources();
		bool apply_pending_world_load();
		bool fail_init(const char* reason);
		void cleanup();

		game_config_t			_config				 = {};
		project_package_meta_t	_package_meta		 = {};
		window_runtime_t		_window				 = {};
		string_t				_init_failure_reason = {};
		string_t				_package_directory	 = {};
		game_world_controller_t _world_controller;
		game_renderer_t			_renderer;
		bool					_renderer_initialized		  = false;
		bool					_world_controller_initialized = false;
		bool					_window_initialized			  = false;
		bool					_frame_allocator_initialized  = false;
		bool					_runtime_initialized		  = false;
		bool					_backend_initialized		  = false;
		bool					_globals_initialized		  = false;
		bool					_initialized				  = false;
	};
}
