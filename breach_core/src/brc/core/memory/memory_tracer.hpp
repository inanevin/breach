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

#ifdef BRC_DEBUG
#define BRC_USE_MEMORY_TRACER 1
#endif

#ifdef BRC_USE_MEMORY_TRACER

#include "core/common/size_definitions.hpp"

#ifdef BRC_PLATFORM_WINDOWS
#include "core/memory/malloc_allocator_map.hpp"
#include "core/data/mutex.hpp"
#include "core/data/hash_map.hpp"
#endif

namespace brc
{
#ifdef BRC_PLATFORM_WINDOWS
#define MEMORY_STACK_TRACE_SIZE 50

	/// <summary>[Engine Internal] Debug allocation record capturing pointer, byte size, and call stack.</summary>
	struct memory_track_t
	{
		void*		   ptr							  = nullptr;
		size_t		   size							  = 0;
		unsigned short stack_size					  = 0;
		void*		   stack[MEMORY_STACK_TRACE_SIZE] = {};
	};

	typedef phmap::flat_hash_map<void*, memory_track_t, phmap::priv::hash_default_hash<void*>, phmap::priv::hash_default_eq<void*>, malloc_allocator_map_t<void*>> alloc_map;
#endif

	/// <summary>
	/// [Engine Internal] Debug-build allocation tracker that records live allocations with stack traces and reports leaks at process exit.
	/// </summary>
	class BRC_API memory_tracer_t final
	{
		memory_tracer_t() = default;
		~memory_tracer_t();
		memory_tracer_t(const memory_tracer_t& other)			 = delete;
		memory_tracer_t& operator=(const memory_tracer_t& other) = delete;

	public:
		/// <summary>[Engine Internal] Returns the process-wide <see cref="memory_tracer_t"/> singleton.</summary>
		static memory_tracer_t& get()
		{
			static memory_tracer_t instance = {};

			return instance;
		}

		/// <summary>[Engine Internal] Records a live allocation of <paramref name="sz"/> bytes at <paramref name="ptr"/>. Thread-safe.</summary>
		void on_allocation(void* ptr, size_t sz);

		/// <summary>[Engine Internal] Removes a tracked allocation at <paramref name="ptr"/>. Thread-safe.</summary>
		void on_free(void* ptr);

#ifdef BRC_PLATFORM_WINDOWS
	private:
		void capture_trace(memory_track_t& track);
		void check_leaks();

	private:
		mutex_t	  _allocation_mtx;
		alloc_map _allocations;
#endif
	};

#define BRC_MEMTRACE_ALLOC(PTR, SIZE) brc::memory_tracer_t::get().on_allocation(PTR, SIZE)
#define BRC_MEMTRACE_DEALLOC(PTR)	  brc::memory_tracer_t::get().on_free(PTR)
}

#else

#define BRC_MEMTRACE_ALLOC(PTR, SIZE)
#define BRC_MEMTRACE_DEALLOC(PTR)
#endif
