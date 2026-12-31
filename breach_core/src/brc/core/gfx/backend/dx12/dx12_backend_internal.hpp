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

#include "dx12_heap.hpp"
#include "core/common/perf_metric.hpp"
#include "core/data/vector.hpp"
#include "core/gfx/common/barrier_description.hpp"
#include "core/gfx/common/descriptor_handle.hpp"
#include "core/gfx/common/gfx_constants.hpp"
#include "core/memory/dynamic_gen_pool.hpp"
#include "sdk/d3dx12.h"
#include "sdk/D3D12MemAlloc.h"
#include <dxgi1_6.h>
#include <wrl/client.h>

namespace brc
{
	struct queue_desc_t;

	struct dx12_resource_t
	{
		D3D12MA::Allocation* ptr						= nullptr;
		gfx_handle_t		 descriptor_index			= {};
		gfx_handle_t		 descriptor_index_secondary = {};
		u32					 size						= 0;
		bool				 is_vram					= false;
	};

	struct dx12_texture_view_t
	{
		gfx_handle_t handle = {};
		u8			 type	= 0;
	};

	struct dx12_texture_t
	{
		D3D12MA::Allocation* ptr = nullptr;
		dx12_texture_view_t	 views[TEXTURE_MAX_VIEWS];
		gfx_handle_t		 shared_handle = {};
		u32					 state		   = resource_state_common;
		u8					 format		   = 0;
		u8					 view_count	   = 0;
		u8					 mip_levels	   = 1;
		u8					 array_length  = 1;
	};

	struct dx12_texture_shared_handle_t
	{
		HANDLE handle = 0;
	};

	struct dx12_sampler_t
	{
		gfx_handle_t descriptor_index = {};
	};

	struct dx12_swapchain_t
	{
		Microsoft::WRL::ComPtr<IDXGISwapChain3> ptr = NULL;
		Microsoft::WRL::ComPtr<ID3D12Resource>	textures[BACK_BUFFER_COUNT];
		u64										size						   = 0;
		gfx_handle_t							rtv_indices[BACK_BUFFER_COUNT] = {};
		u8										format						   = 0;
		u8										image_index					   = 0;
		u8										vsync						   = 0;
		u8										tearing						   = 0;
		HANDLE									frame_latency_waitable		   = NULL;
	};

	struct dx12_semaphore_t
	{
		Microsoft::WRL::ComPtr<ID3D12Fence> ptr = nullptr;
	};

	struct dx12_shader_t
	{
		Microsoft::WRL::ComPtr<ID3D12PipelineState> ptr			   = nullptr;
		Microsoft::WRL::ComPtr<ID3D12RootSignature> root_signature = nullptr;
		u8											topology	   = 0;
		u8											owns_root_sig  = 0;
	};

	struct dx12_indirect_signature_t
	{
		Microsoft::WRL::ComPtr<ID3D12CommandSignature> signature = nullptr;
	};

	struct dx12_command_buffer_t
	{
		Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList4> ptr;
		Microsoft::WRL::ComPtr<ID3D12QueryHeap>			   gpu_timing_heap		= nullptr;
		u64												   gpu_timing_frequency = 0;
		gfx_handle_t									   gpu_timing_readback	= {};
		gpu_timing_queue_e								   gpu_timing_queue		= gpu_timing_queue_e::none;
		bool											   timings_collected	= true;
		gfx_handle_t									   allocator			= {};
	};

	struct dx12_command_allocator_t
	{
		Microsoft::WRL::ComPtr<ID3D12CommandAllocator> ptr;
	};

	struct dx12_queue_t
	{
		Microsoft::WRL::ComPtr<ID3D12CommandQueue> ptr;
		u64										   timestamp_frequency = 0;
	};

	struct dx12_bind_layout_t
	{
		Microsoft::WRL::ComPtr<ID3D12RootSignature> root_signature = nullptr;
	};

	/// <summary>[Engine Internal] Owns the native device and its pools for one DX12 backend lifetime.</summary>
	struct dx12_backend_state_t
	{
		dx12_backend_state_t() = default;
		~dx12_backend_state_t();
		dx12_backend_state_t(const dx12_backend_state_t& other)			   = delete;
		dx12_backend_state_t& operator=(const dx12_backend_state_t& other) = delete;

		gfx_handle_t create_queue(const queue_desc_t& desc);

		Microsoft::WRL::ComPtr<IDXGIFactory4>	   factory	 = nullptr;
		Microsoft::WRL::ComPtr<IDXGIAdapter1>	   adapter	 = nullptr;
		Microsoft::WRL::ComPtr<ID3D12Device>	   device	 = nullptr;
		Microsoft::WRL::ComPtr<D3D12MA::Allocator> allocator = nullptr;

		dynamic_gen_pool_t<dx12_resource_t, gfx_id_t, gfx_handle_tag>			   resources;
		dynamic_gen_pool_t<dx12_texture_t, gfx_id_t, gfx_handle_tag>			   textures;
		dynamic_gen_pool_t<dx12_texture_shared_handle_t, gfx_id_t, gfx_handle_tag> texture_shared_handles;
		dynamic_gen_pool_t<dx12_sampler_t, gfx_id_t, gfx_handle_tag>			   samplers;
		dynamic_gen_pool_t<dx12_swapchain_t, gfx_id_t, gfx_handle_tag>			   swapchains;
		dynamic_gen_pool_t<dx12_semaphore_t, gfx_id_t, gfx_handle_tag>			   semaphores;
		dynamic_gen_pool_t<dx12_shader_t, gfx_id_t, gfx_handle_tag>				   shaders;
		dynamic_gen_pool_t<dx12_command_buffer_t, gfx_id_t, gfx_handle_tag>		   command_buffers;
		dynamic_gen_pool_t<dx12_command_allocator_t, gfx_id_t, gfx_handle_tag>	   command_allocators;
		dynamic_gen_pool_t<dx12_queue_t, gfx_id_t, gfx_handle_tag>				   queues;
		dynamic_gen_pool_t<dx12_indirect_signature_t, gfx_id_t, gfx_handle_tag>	   indirect_signatures;
		dynamic_gen_pool_t<descriptor_handle_t, gfx_id_t, gfx_handle_tag>		   descriptors;
		dynamic_gen_pool_t<dx12_bind_layout_t, gfx_id_t, gfx_handle_tag>		   bind_layouts;

		dx12_heap_t heap_rtv		 = {};
		dx12_heap_t heap_dsv		 = {};
		dx12_heap_t heap_gpu_buffer	 = {};
		dx12_heap_t heap_gpu_sampler = {};

		vector_t<CD3DX12_ROOT_PARAMETER1>	reuse_root_params	  = {};
		vector_t<D3D12_STATIC_SAMPLER_DESC> reuse_static_samplers = {};

#ifdef BRC_DEBUG
		Microsoft::WRL::ComPtr<ID3D12InfoQueue1> info_queue		  = nullptr;
		DWORD									 message_callback = 0;
#endif
		bool tearing_supported = false;
	};
}
