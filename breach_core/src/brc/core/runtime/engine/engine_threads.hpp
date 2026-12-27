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

#include "core/common/brc_exports.hpp"

#include "core/common/size_definitions.hpp"
#include "core/data/atomic.hpp"

#include <functional>
#include <thread>

namespace brc
{
	/// <summary>[Engine Internal] Stores hashed thread IDs identifying the active main and render threads (0 when unassigned).</summary>
	struct engine_thread_ids_t
	{
		atomic_t<u64> main_thread_id   = 0;
		atomic_t<u64> render_thread_id = 0;
	};

	/// <summary>[Engine Internal] Global thread ID registry populated by engine/editor bootstrap and render thread startup.</summary>
	extern BRC_API engine_thread_ids_t g_engine_thread_ids;

	/// <summary>[Engine Internal] RAII scope that temporarily grants the current thread render-access privileges for assertions when the render thread is paused/synchronized.</summary>
	class BRC_API render_access_scope_t final
	{
	public:
		render_access_scope_t();
		~render_access_scope_t();
		render_access_scope_t(const render_access_scope_t&)			   = delete;
		render_access_scope_t& operator=(const render_access_scope_t&) = delete;
	};

	/// <summary>[Engine Internal] RAII scope that temporarily marks the current thread as satisfying <see cref="is_main_thread"/> checks (e.g., during synchronized handoffs or tests).</summary>
	class BRC_API main_thread_scope_t final
	{
	public:
		main_thread_scope_t();
		~main_thread_scope_t();
		main_thread_scope_t(const main_thread_scope_t&)			   = delete;
		main_thread_scope_t& operator=(const main_thread_scope_t&) = delete;
	};

	/// <summary>Returns true if the calling thread is the registered main thread or inside an active <see cref="main_thread_scope_t"/>.</summary>
	BRC_API bool is_main_thread();

	/// <summary>Returns true if the calling thread is the registered render thread.</summary>
	BRC_API bool is_render_thread();

	/// <summary>Returns true if the calling thread may safely read render-thread state (render thread is not running, calling thread is the render thread, or inside a <see cref="render_access_scope_t"/>).</summary>
	BRC_API bool is_render_access_thread();
}

#define BRC_THIS_THREAD_ID()	static_cast<u64>(std::hash<std::thread::id>{}(std::this_thread::get_id()))
#define BRC_IS_RENDER_RUNNING() (brc::g_engine_thread_ids.render_thread_id.load() != 0)
#define BRC_IS_MAIN_THREAD()	(brc::is_main_thread())
#define BRC_IS_RENDER_THREAD()	(brc::is_render_thread())
