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

#ifndef __OBJC__
#error metal_backend_internal.hpp must only be included from Objective-C++ (.mm) translation units
#endif

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <metal_irconverter_runtime/metal_irconverter_runtime.h>

#include "core/data/vector.hpp"
#include "core/gfx/common/descriptor_handle.hpp"
#include "core/gfx/common/descriptions.hpp"
#include "core/gfx/common/gfx_constants.hpp"
#include "core/memory/dynamic_gen_pool.hpp"

namespace brc
{
	/// <summary>[Engine Internal] Linear + free-list bindless descriptor table backed by a shared <c>MTLBuffer</c> of <c>IRDescriptorTableEntry</c> slots.</summary>
	class metal_descriptor_heap_t final
	{
	private:
		struct block_t
		{
			u32 start = 0;
			u32 count = 0;
		};

	public:
		metal_descriptor_heap_t()										   = default;
		~metal_descriptor_heap_t()										   = default;
		metal_descriptor_heap_t(const metal_descriptor_heap_t&)			   = delete;
		metal_descriptor_heap_t& operator=(const metal_descriptor_heap_t&) = delete;

		/// <summary>[Engine Internal] Allocates the backing shared <c>MTLBuffer</c> for <paramref name="num_descriptors"/> entries and registers it with <paramref name="residency_set"/>.</summary>
		bool init(id<MTLDevice> device, id<MTLResidencySet> residency_set, u32 num_descriptors, u32 free_block_initial_capacity, const char* label);

		/// <summary>[Engine Internal] Removes the backing buffer from <paramref name="residency_set"/>, releases it, and updates VRAM metrics.</summary>
		void uninit(id<MTLResidencySet> residency_set);

		/// <summary>[Engine Internal] Allocates a contiguous block of <paramref name="count"/> descriptor entries from the free list or bump cursor.</summary>
		descriptor_handle_t get_heap_handle_block(u32 count);

		/// <summary>[Engine Internal] Zeroes and returns a previously allocated descriptor range <paramref name="handle"/> to the free-block list.</summary>
		void remove_handle(const descriptor_handle_t& handle);

		/// <summary>[Engine Internal] Returns a CPU pointer to the <c>IRDescriptorTableEntry</c> at <paramref name="index"/>.</summary>
		inline IRDescriptorTableEntry* get_entry(u32 index) const
		{
			return _entries + index;
		}

		/// <summary>[Engine Internal] Returns the backing shared <c>MTLBuffer</c>.</summary>
		inline id<MTLBuffer> get_buffer() const
		{
			return _buffer;
		}

		/// <summary>[Engine Internal] Returns the base GPU virtual address of the descriptor table buffer.</summary>
		inline u64 get_gpu_start() const
		{
			return _gpu_start;
		}

		/// <summary>[Engine Internal] Returns the maximum number of descriptors in the table.</summary>
		inline u32 get_max_descriptors() const
		{
			return _max_descriptors;
		}

	private:
		id<MTLBuffer>			_buffer			  = nil;
		IRDescriptorTableEntry* _entries		  = nullptr;
		u64						_gpu_start		  = 0;
		u64						_byte_size		  = 0;
		vector_t<block_t>		_available_blocks = {};
		u32						_max_descriptors  = 0;
		u32						_current_index	  = 0;
	};

	/// <summary>[Engine Internal] Metal command queue pool entry.</summary>
	struct metal_queue_t
	{
		id<MTLCommandQueue> ptr	 = nil;
		command_type_e		type = command_type_e::graphics;
	};

	/// <summary>[Engine Internal] Metal timeline semaphore pool entry backed by <c>MTLSharedEvent</c>.</summary>
	struct metal_semaphore_t
	{
		id<MTLSharedEvent> ptr = nil;
	};

	/// <summary>[Engine Internal] Metal bind layout pool entry tracking root constant and static sampler metadata.</summary>
	struct metal_bind_layout_t
	{
		u32	 constant_count		  = 0;
		u8	 constant_visibility  = 0;
		u8	 static_sampler_count = 0;
		bool is_compute			  = false;
		bool is_dyn_indexed		  = false;
		bool finalized			  = false;
	};

	/// <summary>[Engine Internal] PIMPL state owned by <see cref="metal_backend_t"/> holding Objective-C/Metal objects and resource pools.</summary>
	struct metal_backend_state_t
	{
		id<MTLDevice>		device			= nil;
		id<MTLResidencySet> residency_set	= nil;
		bool				residency_dirty = false;

		metal_descriptor_heap_t heap_gpu_buffer	 = {};
		metal_descriptor_heap_t heap_gpu_sampler = {};

		dynamic_gen_pool_t<metal_queue_t, gfx_id_t, gfx_handle_tag>		  queues	   = {};
		dynamic_gen_pool_t<metal_semaphore_t, gfx_id_t, gfx_handle_tag>	  semaphores   = {};
		dynamic_gen_pool_t<descriptor_handle_t, gfx_id_t, gfx_handle_tag> descriptors  = {};
		dynamic_gen_pool_t<metal_bind_layout_t, gfx_id_t, gfx_handle_tag> bind_layouts = {};

		/// <summary>[Engine Internal] Marks <paramref name="allocation"/> for inclusion in the persistent residency set.</summary>
		void add_residency_allocation(id<MTLAllocation> allocation);

		/// <summary>[Engine Internal] Marks <paramref name="allocation"/> for removal from the persistent residency set.</summary>
		void remove_residency_allocation(id<MTLAllocation> allocation);

		/// <summary>[Engine Internal] Commits any pending residency set additions or removals to Metal.</summary>
		void commit_residency_if_dirty();
	};
}
