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

#define IR_PRIVATE_IMPLEMENTATION
#include "core/gfx/backend/metal/metal_backend_internal.hpp"

#include "core/gfx/backend/metal/metal_backend.hpp"
#include "core/gfx/common/barrier_description.hpp"
#include "core/gfx/common/commands.hpp"
#include "core/gfx/common/descriptions.hpp"
#include "core/gfx/common/shader_description.hpp"
#include "core/io/assert.hpp"
#include "core/io/error_reporting.hpp"
#include "core/io/log.hpp"
#include "core/memory/memory.hpp"
#include "core/memory/memory_tracer.hpp"
#include "core/runtime/engine/engine_threads.hpp"
#include "core/runtime/engine/perf_metrics.hpp"

namespace brc
{
	namespace
	{
		constexpr NSUInteger METAL_COMMAND_QUEUE_MAX_BUFFERS = 256;
	}

	bool metal_descriptor_heap_t::init(id<MTLDevice> device, id<MTLResidencySet> residency_set, u32 num_descriptors, u32 free_block_initial_capacity, const char* label)
	{
		BRC_ASSERT(device != nil);
		BRC_ASSERT(num_descriptors != 0);

		_max_descriptors = num_descriptors;
		_current_index	 = 0;
		_byte_size		 = static_cast<u64>(num_descriptors) * sizeof(IRDescriptorTableEntry);
		_available_blocks.reserve(free_block_initial_capacity);

		_buffer = [device newBufferWithLength:static_cast<NSUInteger>(_byte_size) options:MTLResourceStorageModeShared];

		if (_buffer == nil)
		{
			BRC_ERR("failed to allocate Metal bindless descriptor table buffer ({0} bytes)", _byte_size);
			return false;
		}

		if (label != nullptr)
			_buffer.label = [NSString stringWithUTF8String:label];

		_entries   = static_cast<IRDescriptorTableEntry*>(_buffer.contents);
		_gpu_start = _buffer.gpuAddress;
		BRC_MEMSET(_entries, 0, static_cast<size_t>(_byte_size));

		if (residency_set != nil)
			[residency_set addAllocation:_buffer];

		BRC_MEMTRACE_ALLOC((__bridge void*)_buffer, _byte_size);
		perf_metrics_t::get().add_vram_usage_bytes(_byte_size);

		return true;
	}

	void metal_descriptor_heap_t::uninit(id<MTLResidencySet> residency_set)
	{
		if (_buffer == nil)
			return;

		perf_metrics_t::get().subtract_vram_usage_bytes(_byte_size);
		BRC_MEMTRACE_DEALLOC((__bridge void*)_buffer);

		if (residency_set != nil)
			[residency_set removeAllocation:_buffer];

		_buffer			 = nil;
		_entries		 = nullptr;
		_gpu_start		 = 0;
		_byte_size		 = 0;
		_max_descriptors = 0;
		_current_index	 = 0;
		_available_blocks.resize(0);
	}

	descriptor_handle_t metal_descriptor_heap_t::get_heap_handle_block(u32 count)
	{
		BRC_ASSERT(_entries != nullptr);
		BRC_ASSERT(count != 0);

		for (auto it = _available_blocks.begin(); it != _available_blocks.end(); ++it)
		{
			block_t& block = *it;

			if (block.count >= count)
			{
				const u32				  start_index = block.start;
				const descriptor_handle_t handle	  = {
					.cpu   = reinterpret_cast<size_t>(_entries + start_index),
					.gpu   = _gpu_start + static_cast<u64>(start_index) * sizeof(IRDescriptorTableEntry),
					.index = start_index,
					.count = count,
				};

				block.start += count;
				block.count -= count;

				if (block.count == 0)
					_available_blocks.erase(it);

				return handle;
			}
		}

		u32		  new_id	= 0;
		const u32 block_end = _current_index + count;

		if (block_end <= _max_descriptors)
		{
			new_id		   = _current_index;
			_current_index = block_end;
		}
		else
		{
			BRC_ASSERT(false);
			BRC_ERR("MetalBackend -> Ran out of descriptor heap handles, need to increase heap size.");
		}

		return {
			.cpu   = reinterpret_cast<size_t>(_entries + new_id),
			.gpu   = _gpu_start + static_cast<u64>(new_id) * sizeof(IRDescriptorTableEntry),
			.index = new_id,
			.count = count,
		};
	}

	void metal_descriptor_heap_t::remove_handle(const descriptor_handle_t& handle)
	{
		if (handle.count == 0)
			return;

		BRC_ASSERT(_entries != nullptr);
		BRC_ASSERT(handle.index + handle.count <= _max_descriptors);

		BRC_MEMSET(_entries + handle.index, 0, static_cast<size_t>(handle.count) * sizeof(IRDescriptorTableEntry));

		const block_t block = {handle.index, handle.count};
		_available_blocks.push_back(block);
	}

	void metal_backend_state_t::add_residency_allocation(id<MTLAllocation> allocation)
	{
		if (allocation == nil || residency_set == nil)
			return;

		[residency_set addAllocation:allocation];
		residency_dirty = true;
	}

	void metal_backend_state_t::remove_residency_allocation(id<MTLAllocation> allocation)
	{
		if (allocation == nil || residency_set == nil)
			return;

		[residency_set removeAllocation:allocation];
		residency_dirty = true;
	}

	void metal_backend_state_t::commit_residency_if_dirty()
	{
		if (!residency_dirty || residency_set == nil)
			return;

		[residency_set commit];
		residency_dirty = false;
	}

	bool metal_backend_t::init(const metal_backend_config_t& config)
	{
		if (_state != nullptr)
			return false;

		BRC_ASSERT(config.queue_initial_capacity >= 3);
		BRC_ASSERT(config.resource_descriptor_max_count != 0);
		BRC_ASSERT(config.sampler_descriptor_max_count != 0);

		@autoreleasepool
		{
			id<MTLDevice> device = MTLCreateSystemDefaultDevice();

			if (device == nil)
			{
				BRC_ERR("failed to create default Metal device");
				return false;
			}

			const char* device_name = device.name != nil ? device.name.UTF8String : "Unknown Metal GPU";

			if (![device supportsFamily:MTLGPUFamilyApple7])
			{
				BRC_ERR("Metal device {0} does not support Apple Silicon GPU family 7 (Apple M1+ required)", device_name);
				return false;
			}

			if (![device supportsFamily:MTLGPUFamilyMetal3])
			{
				BRC_ERR("Metal device {0} does not support Metal 3", device_name);
				return false;
			}

			if (device.argumentBuffersSupport != MTLArgumentBuffersTier2)
			{
				BRC_ERR("Metal device {0} does not support Tier 2 argument buffers", device_name);
				return false;
			}

			error_reporting_t::get().set_gpu_info(device_name, 0);

			const u64 working_set_mb = device.recommendedMaxWorkingSetSize / (1024ull * 1024ull);
			BRC_INFO("selected Metal device {0}, recommended working set {1} mb", device_name, working_set_mb);

			MTLResidencySetDescriptor* residency_desc = [[MTLResidencySetDescriptor alloc] init];
			residency_desc.label					  = @"BreachResidencySet";
			residency_desc.initialCapacity			  = static_cast<NSUInteger>(config.resource_initial_capacity) + static_cast<NSUInteger>(config.texture_initial_capacity) + 16u;

			NSError*			residency_error = nil;
			id<MTLResidencySet> residency_set	= [device newResidencySetWithDescriptor:residency_desc error:&residency_error];

			if (residency_set == nil)
			{
				const char* err_str = residency_error != nil && residency_error.localizedDescription != nil ? residency_error.localizedDescription.UTF8String : "unknown error";
				BRC_ERR("failed to create Metal residency set: {0}", err_str);
				return false;
			}

			[residency_set requestResidency];

			_state				  = new metal_backend_state_t();
			_state->device		  = device;
			_state->residency_set = residency_set;

			_state->queues.reserve(config.queue_initial_capacity);
			_state->semaphores.reserve(config.semaphore_initial_capacity);
			_state->descriptors.reserve(config.descriptor_initial_capacity);
			_state->bind_layouts.reserve(config.bind_layout_initial_capacity);

			if (!_state->heap_gpu_buffer.init(_state->device, _state->residency_set, config.resource_descriptor_max_count, config.descriptor_free_block_initial_capacity, "BindlessResourceTable"))
			{
				uninit();
				return false;
			}

			if (!_state->heap_gpu_sampler.init(_state->device, _state->residency_set, config.sampler_descriptor_max_count, config.descriptor_free_block_initial_capacity, "BindlessSamplerTable"))
			{
				uninit();
				return false;
			}

			_state->residency_dirty = true;
			_state->commit_residency_if_dirty();

			_queue_graphics = create_queue({
				.type		= command_type_e::graphics,
				.debug_name = {"GfxQueue"},
			});
			_queue_transfer = create_queue({
				.type		= command_type_e::transfer,
				.debug_name = {"TransferQueue"},
			});
			_queue_compute	= create_queue({
				.type		= command_type_e::compute,
				.debug_name = {"CmpQueue"},
			});

			if (_queue_graphics.is_null() || _queue_transfer.is_null() || _queue_compute.is_null())
			{
				BRC_ERR("failed to create default Metal command queues");
				uninit();
				return false;
			}
		}

		return true;
	}

	void metal_backend_t::uninit()
	{
		if (_state == nullptr)
			return;

		@autoreleasepool
		{
			if (!_queue_graphics.is_null())
				destroy_queue(_queue_graphics);

			if (!_queue_transfer.is_null())
				destroy_queue(_queue_transfer);

			if (!_queue_compute.is_null())
				destroy_queue(_queue_compute);

			_queue_graphics = {};
			_queue_transfer = {};
			_queue_compute	= {};

			BRC_ASSERT(_state->semaphores.empty());
			BRC_ASSERT(_state->queues.empty());
			BRC_ASSERT(_state->descriptors.empty());
			BRC_ASSERT(_state->bind_layouts.empty());

			_state->heap_gpu_buffer.uninit(_state->residency_set);
			_state->heap_gpu_sampler.uninit(_state->residency_set);

			if (_state->residency_set != nil)
			{
				[_state->residency_set removeAllAllocations];
				[_state->residency_set commit];
				[_state->residency_set endResidency];
				_state->residency_set = nil;
			}

			_state->device = nil;
			delete _state;
			_state = nullptr;
		}
	}

	void metal_backend_t::reset_command_buffer(gfx_handle_t cmd_buffer)
	{
	}

	void metal_backend_t::reset_command_buffer_transfer(gfx_handle_t cmd_buffer)
	{
	}

	void metal_backend_t::close_command_buffer(gfx_handle_t cmd_buffer)
	{
	}

	void metal_backend_t::submit_commands(gfx_handle_t queue, const gfx_handle_t* commands, u8 commands_count)
	{
	}

	void metal_backend_t::queue_wait(gfx_handle_t queue, const gfx_handle_t* semaphores, const u64* semaphore_values, u8 semaphore_count)
	{
		if (semaphore_count == 0)
			return;

		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_queue_t&		 q	= _state->queues.get(queue);
			id<MTLCommandBuffer> cb = [q.ptr commandBuffer];
			BRC_ASSERT(cb != nil);

			for (u8 i = 0; i < semaphore_count; i++)
			{
				const metal_semaphore_t& sem = _state->semaphores.get(semaphores[i]);
				[cb encodeWaitForEvent:sem.ptr value:semaphore_values[i]];
			}

			[cb commit];
		}
	}

	void metal_backend_t::queue_signal(gfx_handle_t queue, const gfx_handle_t* semaphores, const u64* semaphore_values, u8 semaphore_count)
	{
		if (semaphore_count == 0)
			return;

		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_queue_t&		 q	= _state->queues.get(queue);
			id<MTLCommandBuffer> cb = [q.ptr commandBuffer];
			BRC_ASSERT(cb != nil);

			for (u8 i = 0; i < semaphore_count; i++)
			{
				const metal_semaphore_t& sem = _state->semaphores.get(semaphores[i]);
				[cb encodeSignalEvent:sem.ptr value:semaphore_values[i]];
			}

			[cb commit];
		}
	}

	void metal_backend_t::present(const gfx_handle_t* swapchains, u8 swapchain_count)
	{
	}

	u8 metal_backend_t::get_back_buffer_index(gfx_handle_t swapchain)
	{
		return 0;
	}

	void metal_backend_t::wait_for_swapchain_latency(gfx_handle_t swapchain)
	{
	}

	gpu_index_t metal_backend_t::get_resource_gpu_index(gfx_handle_t resource, bool use_secondary)
	{
		return NULL_GPU_INDEX;
	}

	gpu_index_t metal_backend_t::get_texture_gpu_index(gfx_handle_t texture, u8 view_index)
	{
		return NULL_GPU_INDEX;
	}

	u32 metal_backend_t::get_texture_state(gfx_handle_t texture) const
	{
		return resource_state_common;
	}

	void metal_backend_t::set_texture_state(gfx_handle_t texture, u32 state)
	{
	}

	gpu_index_t metal_backend_t::get_sampler_gpu_index(gfx_handle_t sampler)
	{
		return NULL_GPU_INDEX;
	}

	gfx_handle_t metal_backend_t::create_resource(const resource_desc_t& desc)
	{
		return {};
	}

	gfx_handle_t metal_backend_t::create_texture(const texture_desc_t& desc)
	{
		return {};
	}

	gfx_handle_t metal_backend_t::create_sampler(const sampler_desc_t& desc)
	{
		return {};
	}

	gfx_handle_t metal_backend_t::create_swapchain(const swapchain_desc_t& desc)
	{
		return {};
	}

	gfx_handle_t metal_backend_t::recreate_swapchain(const swapchain_recreate_desc_t& desc)
	{
		return {};
	}

	gfx_handle_t metal_backend_t::create_semaphore()
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		const gfx_handle_t id  = _state->semaphores.add();
		metal_semaphore_t& sem = _state->semaphores.get(id);
		sem.ptr				   = [_state->device newSharedEvent];
		BRC_ASSERT(sem.ptr != nil);
		sem.ptr.signaledValue = 0;

		return id;
	}

	gfx_handle_t metal_backend_t::create_shader(const shader_desc_t& desc, span_t<const shader_blob_t> blobs, gfx_handle_t existing_layout)
	{
		return {};
	}

	gfx_handle_t metal_backend_t::create_command_buffer(const command_buffer_desc_t& desc)
	{
		return {};
	}

	gfx_handle_t metal_backend_t::create_queue(const queue_desc_t& desc)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		id<MTLCommandQueue> queue = [_state->device newCommandQueueWithMaxCommandBufferCount:METAL_COMMAND_QUEUE_MAX_BUFFERS];

		if (queue == nil)
		{
			BRC_ERR("failed to create Metal command queue {0}", desc.debug_name);
			return {};
		}

		queue.label = [NSString stringWithUTF8String:desc.debug_name];

		if (_state->residency_set != nil)
			[queue addResidencySet:_state->residency_set];

		const gfx_handle_t id = _state->queues.add();
		metal_queue_t&	   q  = _state->queues.get(id);
		q.ptr				  = queue;
		q.type				  = desc.type;

		return id;
	}

	gfx_handle_t metal_backend_t::create_empty_bind_layout()
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		return _state->bind_layouts.add();
	}

	gfx_handle_t metal_backend_t::create_indirect_signature(const indirect_signature_desc_t& desc)
	{
		return {};
	}

	void metal_backend_t::destroy_indirect_signature(gfx_handle_t sig)
	{
	}

	void metal_backend_t::bind_layout_add_constant(gfx_handle_t layout, u32 count, u32 set, u32 binding, u8 shader_stage_visibility)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);
		BRC_ASSERT(set == 0 && binding == 0);

		metal_bind_layout_t& bl = _state->bind_layouts.get(layout);
		bl.constant_count		= count;
		bl.constant_visibility	= shader_stage_visibility;
	}

	void metal_backend_t::bind_layout_add_immutable_sampler(gfx_handle_t layout, u32 set, u32 binding, const sampler_desc_t& desc, u8 shader_stage_visibility)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);
		BRC_ASSERT(set == 0);

		metal_bind_layout_t& bl = _state->bind_layouts.get(layout);
		bl.static_sampler_count++;
	}

	void metal_backend_t::finalize_bind_layout(gfx_handle_t id, bool is_compute, bool is_dyn_index, const char* name)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_bind_layout_t& bl = _state->bind_layouts.get(id);
		bl.is_compute			= is_compute;
		bl.is_dyn_indexed		= is_dyn_index;
		bl.finalized			= true;
	}

	void metal_backend_t::destroy_resource(gfx_handle_t id)
	{
	}

	void metal_backend_t::destroy_texture(gfx_handle_t id)
	{
	}

	void metal_backend_t::destroy_sampler(gfx_handle_t id)
	{
	}

	void metal_backend_t::destroy_swapchain(gfx_handle_t id)
	{
	}

	void metal_backend_t::destroy_semaphore(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_semaphore_t& sem = _state->semaphores.get(id);
		sem.ptr				   = nil;
		_state->semaphores.remove(id);
	}

	void metal_backend_t::destroy_shader(gfx_handle_t id)
	{
	}

	void metal_backend_t::destroy_command_buffer(gfx_handle_t id)
	{
	}

	void metal_backend_t::destroy_queue(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_queue_t& q = _state->queues.get(id);

		if (q.ptr != nil && _state->residency_set != nil)
			[q.ptr removeResidencySet:_state->residency_set];

		q.ptr = nil;
		_state->queues.remove(id);
	}

	void metal_backend_t::destroy_bind_layout(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		_state->bind_layouts.remove(id);
	}

	void metal_backend_t::wait_semaphore(gfx_handle_t id, u64 value) const
	{
		BRC_ASSERT(_state != nullptr);

		const metal_semaphore_t& sem = _state->semaphores.get(id);

		while (sem.ptr.signaledValue < value)
			[sem.ptr waitUntilSignaledValue:value timeoutMS:UINT64_MAX];
	}

	u64 metal_backend_t::get_completed_semaphore_value(gfx_handle_t id) const
	{
		BRC_ASSERT(_state != nullptr);

		const metal_semaphore_t& sem = _state->semaphores.get(id);
		return sem.ptr.signaledValue;
	}

	void metal_backend_t::map_resource(gfx_handle_t id, u8*& ptr) const
	{
		ptr = nullptr;
	}

	void metal_backend_t::unmap_resource(gfx_handle_t id) const
	{
	}

	u32 metal_backend_t::align_texture_size(u32 size)
	{
		return (size + 255u) & ~255u;
	}

	u32 metal_backend_t::align_texture_size_pitch(u32 size)
	{
		return (size + 255u) & ~255u;
	}

	bool metal_backend_t::get_timing(gfx_handle_t cmd_buffer, perf_metric_t& metric)
	{
		return false;
	}

	void metal_backend_t::cmd_begin_event(gfx_handle_t cmd_list, const char* label)
	{
	}

	void metal_backend_t::cmd_end_event(gfx_handle_t cmd_list)
	{
	}

	void metal_backend_t::cmd_begin_render_pass(gfx_handle_t cmd_list, const command_begin_render_pass_t& command)
	{
	}

	void metal_backend_t::cmd_begin_render_pass_depth(gfx_handle_t cmd_list, const command_begin_render_pass_depth_t& command)
	{
	}

	void metal_backend_t::cmd_begin_render_pass_depth_read_only(gfx_handle_t cmd_list, const command_begin_render_pass_depth_t& command)
	{
	}

	void metal_backend_t::cmd_begin_render_pass_depth_only(gfx_handle_t cmd_list, const command_begin_render_pass_depth_only_t& command)
	{
	}

	void metal_backend_t::cmd_begin_render_pass_swapchain(gfx_handle_t cmd_list, const command_begin_render_pass_swapchain_t& command)
	{
	}

	void metal_backend_t::cmd_begin_render_pass_swapchain_depth(gfx_handle_t cmd_list, const command_begin_render_pass_swapchain_depth_t& command)
	{
	}

	void metal_backend_t::cmd_end_render_pass(gfx_handle_t cmd_list, const command_end_render_pass_t& command) const
	{
	}

	void metal_backend_t::cmd_set_scissors(gfx_handle_t cmd_list, const command_set_scissors_t& command) const
	{
	}

	void metal_backend_t::cmd_set_viewport(gfx_handle_t cmd_list, const command_set_viewport_t& command) const
	{
	}

	void metal_backend_t::cmd_bind_pipeline(gfx_handle_t cmd_list, const command_bind_pipeline_t& command) const
	{
	}

	void metal_backend_t::cmd_bind_pipeline_compute(gfx_handle_t cmd_list, const command_bind_pipeline_compute_t& command) const
	{
	}

	void metal_backend_t::cmd_draw_instanced(gfx_handle_t cmd_list, const command_draw_instanced_t& command) const
	{
	}

	void metal_backend_t::cmd_draw_indexed_instanced(gfx_handle_t cmd_list, const command_draw_indexed_instanced_t& command) const
	{
	}

	void metal_backend_t::cmd_execute_indirect(gfx_handle_t cmd_list, const command_execute_indirect_t& command) const
	{
	}

	void metal_backend_t::cmd_bind_vertex_buffers(gfx_handle_t cmd_list, const command_bind_vertex_buffers_t& command) const
	{
	}

	void metal_backend_t::cmd_bind_index_buffers(gfx_handle_t cmd_list, const command_bind_index_buffers_t& command) const
	{
	}

	void metal_backend_t::cmd_copy_resource(gfx_handle_t cmd_list, const command_copy_resource_t& command) const
	{
	}

	void metal_backend_t::cmd_copy_resource_region(gfx_handle_t cmd_list, const command_copy_resource_region_t& command) const
	{
	}

	void metal_backend_t::cmd_copy_buffer_to_texture(gfx_handle_t cmd_list, const command_copy_buffer_to_texture_t& command)
	{
	}

	void metal_backend_t::cmd_copy_buffer_region_to_texture(gfx_handle_t cmd_list, const command_copy_buffer_region_to_texture_t& command) const
	{
	}

	void metal_backend_t::cmd_copy_texture_to_buffer(gfx_handle_t cmd_list, const command_copy_texture_to_buffer_t& command) const
	{
	}

	void metal_backend_t::cmd_copy_texture_to_texture(gfx_handle_t cmd_list, const command_copy_texture_to_texture_t& command) const
	{
	}

	void metal_backend_t::cmd_bind_constants(gfx_handle_t cmd_list, const command_bind_constants_t& command) const
	{
	}

	void metal_backend_t::cmd_bind_constants_compute(gfx_handle_t cmd_list, const command_bind_constants_t& command) const
	{
	}

	void metal_backend_t::cmd_bind_layout(gfx_handle_t cmd_list, const command_bind_layout_t& command) const
	{
	}

	void metal_backend_t::cmd_bind_layout_compute(gfx_handle_t cmd_list, const command_bind_layout_compute_t& command) const
	{
	}

	void metal_backend_t::cmd_dispatch(gfx_handle_t cmd_list, const command_dispatch_t& command) const
	{
	}

	void metal_backend_t::cmd_barrier(gfx_handle_t cmd_list, const command_barrier_t& command)
	{
	}
}
