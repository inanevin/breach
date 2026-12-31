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
#import <QuartzCore/CATransaction.h>
#include <metal_irconverter_runtime/metal_irconverter_runtime.h>
#include <mutex>

#include "core/common/perf_metric.hpp"
#include "core/data/vector.hpp"
#include "core/gfx/common/commands.hpp"
#include "core/gfx/common/descriptor_handle.hpp"
#include "core/gfx/common/descriptions.hpp"
#include "core/gfx/common/gfx_constants.hpp"
#include "core/gfx/util/gfx_util.hpp"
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

	/// <summary>[Engine Internal] Metal GPU buffer pool entry.</summary>
	struct metal_resource_t
	{
		id<MTLBuffer> ptr						 = nil;
		gfx_handle_t  descriptor_index			 = {};
		gfx_handle_t  descriptor_index_secondary = {};
		u32			  size						 = 0;
		bool		  is_vram					 = false;
	};

	/// <summary>[Engine Internal] Single texture view entry (SRV, UAV, RTV, or DSV) owned by <see cref="metal_texture_t"/>.</summary>
	struct metal_texture_view_t
	{
		id<MTLTexture> view_texture	  = nil;
		gfx_handle_t   handle		  = {};
		u8			   type			  = 0;
		u8			   base_arr_level = 0;
		u8			   level_count	  = 1;
		u8			   base_mip_level = 0;
		u8			   mip_count	  = 1;
		u8			   read_only	  = 0;
	};

	/// <summary>[Engine Internal] Metal GPU texture pool entry and its attached views.</summary>
	struct metal_texture_t
	{
		id<MTLTexture>		 ptr					  = nil;
		metal_texture_view_t views[TEXTURE_MAX_VIEWS] = {};
		MTLPixelFormat		 metal_format			  = MTLPixelFormatInvalid;
		u64					 allocated_size			  = 0;
		u32					 state					  = 0;
		format_e			 brc_format				  = format_e::undefined;
		u8					 view_count				  = 0;
		u8					 mip_levels				  = 1;
		u8					 array_length			  = 1;
		bool				 is_depth				  = false;
	};

	/// <summary>[Engine Internal] Metal bindless sampler pool entry.</summary>
	struct metal_sampler_t
	{
		id<MTLSamplerState> ptr				 = nil;
		gfx_handle_t		descriptor_index = {};
	};

	/// <summary>[Engine Internal] Metal presentation swapchain backed by a <c>CAMetalLayer</c>.</summary>
	struct metal_swapchain_t
	{
		CAMetalLayer*		layer			 = nil;
		id<CAMetalDrawable> current_drawable = nil;
		id<MTLSharedEvent>	latency_event	 = nil;
		MTLPixelFormat		metal_format	 = MTLPixelFormatBGRA8Unorm_sRGB;
		u64					submitted_frame	 = 0;
		u64					size			 = 0;
		u8					image_index		 = 0;
		u8					vsync			 = 1;
	};

	/// <summary>[Engine Internal] Metal command queue pool entry with per-queue bindless synchronization primitives.</summary>
	struct metal_queue_t
	{
		id<MTLCommandQueue> ptr			 = nil;
		id<MTLFence>		sync_fence	 = nil;
		id<MTLBuffer>		sync_scratch = nil;
		id<MTLEvent>		serial_event = nil;
		u64					serial_value = 0;
		command_type_e		type		 = command_type_e::graphics;
	};

	/// <summary>[Engine Internal] Metal timeline semaphore pool entry backed by <c>MTLSharedEvent</c>.</summary>
	struct metal_semaphore_t
	{
		id<MTLSharedEvent> ptr = nil;
	};

	/// <summary>[Engine Internal] Metal bind layout pool entry owning immutable static samplers and their GPU descriptor table.</summary>
	struct metal_bind_layout_t
	{
		static constexpr u8 MAX_STATIC_SAMPLERS = gfx_util_t::GLOBAL_STATIC_SAMPLER_MAX;

		id<MTLSamplerState> static_samplers[MAX_STATIC_SAMPLERS]		 = {};
		f32					static_sampler_lod_bias[MAX_STATIC_SAMPLERS] = {};
		id<MTLBuffer>		static_sampler_table						 = nil;
		u64					static_sampler_table_gpu_va					 = 0;
		u32					constant_count								 = 0;
		u8					constant_visibility							 = 0;
		u8					static_sampler_count						 = 0;
		bool				is_compute									 = false;
		bool				is_dyn_indexed								 = false;
		bool				finalized									 = false;
	};

	/// <summary>[Engine Internal] Compiled Metal graphics or compute pipeline state plus fixed-function rasterizer and depth-stencil states.</summary>
	struct metal_shader_t
	{
		id<MTLRenderPipelineState>	render_pso		  = nil;
		id<MTLComputePipelineState> compute_pso		  = nil;
		id<MTLDepthStencilState>	depth_stencil	  = nil;
		id<MTLDepthStencilState>	depth_stencil_ro  = nil;
		MTLPrimitiveType			primitive_type	  = MTLPrimitiveTypeTriangle;
		MTLCullMode					cull_mode		  = MTLCullModeBack;
		MTLWinding					front_winding	  = MTLWindingClockwise;
		MTLTriangleFillMode			fill_mode		  = MTLTriangleFillModeFill;
		f32							depth_bias		  = 0.0f;
		f32							depth_bias_slope  = 0.0f;
		f32							depth_bias_clamp  = 0.0f;
		u32							tg_size[3]		  = {1, 1, 1};
		bool						is_compute		  = false;
		bool						needs_draw_params = false;
		bool						has_depth_stencil = false;
	};

	/// <summary>[Engine Internal] Identifies which Metal command encoder is currently open on a <see cref="metal_command_buffer_t"/>.</summary>
	enum class metal_encoder_kind_e : u8
	{
		none,
		render,
		compute,
		blit,
	};

	/// <summary>[Engine Internal] Cached vertex buffer slot binding on a <see cref="metal_command_buffer_t"/>.</summary>
	struct metal_bound_vertex_buffer_t
	{
		gfx_handle_t buffer = {};
		u64			 offset = 0;
		u16			 stride = 0;
		bool		 bound	= false;
	};

	/// <summary>[Engine Internal] Metal command buffer pool entry managing lazy encoder switching, pipeline/constant binding, intra-buffer fence sync, debug groups, and GPU timings.</summary>
	struct metal_command_buffer_t
	{
		static constexpr u8 MAX_DEBUG_GROUP_DEPTH = 32;
		static constexpr u8 MAX_VERTEX_SLOTS	  = 8;

		id<MTLCommandBuffer>		 cmd_buf		   = nil;
		id<MTLCommandBuffer>		 submitted_cmd_buf = nil;
		id<MTLRenderCommandEncoder>	 render_enc		   = nil;
		id<MTLComputeCommandEncoder> compute_enc	   = nil;
		id<MTLBlitCommandEncoder>	 blit_enc		   = nil;
		id<MTLFence>				 queue_fence	   = nil;

		metal_bound_vertex_buffer_t vertex_buffers[MAX_VERTEX_SLOTS]		   = {};
		gfx_handle_t				index_buffer							   = {};
		u64							index_buffer_offset						   = 0;
		gfx_handle_t				bound_gfx_layout						   = {};
		gfx_handle_t				bound_compute_layout					   = {};
		gfx_handle_t				bound_gfx_pipeline						   = {};
		gfx_handle_t				bound_compute_pipeline					   = {};
		u32							gfx_root_constants[constant_max]		   = {};
		u32							compute_root_constants[constant_max]	   = {};
		command_set_viewport_t		cached_viewport							   = {};
		command_set_scissors_t		cached_scissor							   = {};
		NSUInteger					render_pass_width						   = 0;
		NSUInteger					render_pass_height						   = 0;
		u8							debug_group_targets[MAX_DEBUG_GROUP_DEPTH] = {};
		char						debug_name[32]							   = {};
		command_type_e				type									   = command_type_e::graphics;
		metal_encoder_kind_e		active_encoder							   = metal_encoder_kind_e::none;
		gpu_timing_queue_e			gpu_timing_queue						   = gpu_timing_queue_e::graphics;
		u8							index_size								   = 4;
		u8							debug_group_depth						   = 0;
		bool						record_timings							   = false;
		bool						timings_collected						   = true;
		bool						has_viewport							   = false;
		bool						has_scissor								   = false;
		bool						render_pass_skipped						   = false;
		bool						depth_read_only							   = false;
		bool						gfx_constants_dirty						   = true;
		bool						compute_constants_dirty					   = true;
		bool						compute_pipeline_dirty					   = true;
	};

	/// <summary>[Engine Internal] PIMPL state owned by <see cref="metal_backend_t"/> holding Objective-C/Metal objects and resource pools.</summary>
	struct metal_backend_state_t
	{
		id<MTLDevice>		device			= nil;
		id<MTLResidencySet> residency_set	= nil;
		std::mutex			residency_mutex = {};
		bool				residency_dirty = false;

		metal_descriptor_heap_t heap_gpu_buffer	 = {};
		metal_descriptor_heap_t heap_gpu_sampler = {};

		dynamic_gen_pool_t<metal_resource_t, gfx_id_t, gfx_handle_tag>		 resources		 = {};
		dynamic_gen_pool_t<metal_texture_t, gfx_id_t, gfx_handle_tag>		 textures		 = {};
		dynamic_gen_pool_t<metal_sampler_t, gfx_id_t, gfx_handle_tag>		 samplers		 = {};
		dynamic_gen_pool_t<metal_swapchain_t, gfx_id_t, gfx_handle_tag>		 swapchains		 = {};
		dynamic_gen_pool_t<metal_queue_t, gfx_id_t, gfx_handle_tag>			 queues			 = {};
		dynamic_gen_pool_t<metal_semaphore_t, gfx_id_t, gfx_handle_tag>		 semaphores		 = {};
		dynamic_gen_pool_t<metal_shader_t, gfx_id_t, gfx_handle_tag>		 shaders		 = {};
		dynamic_gen_pool_t<metal_command_buffer_t, gfx_id_t, gfx_handle_tag> command_buffers = {};
		dynamic_gen_pool_t<descriptor_handle_t, gfx_id_t, gfx_handle_tag>	 descriptors	 = {};
		dynamic_gen_pool_t<metal_bind_layout_t, gfx_id_t, gfx_handle_tag>	 bind_layouts	 = {};

		/// <summary>[Engine Internal] Marks <paramref name="allocation"/> for inclusion in the persistent residency set.</summary>
		void add_residency_allocation(id<MTLAllocation> allocation);

		/// <summary>[Engine Internal] Marks <paramref name="allocation"/> for removal from the persistent residency set.</summary>
		void remove_residency_allocation(id<MTLAllocation> allocation);

		/// <summary>[Engine Internal] Commits any pending residency set additions or removals to Metal.</summary>
		void commit_residency_if_dirty();
	};
}
