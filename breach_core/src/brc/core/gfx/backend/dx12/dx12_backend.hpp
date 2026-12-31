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
#include "core/common/perf_metric.hpp"
#include "core/common/size_definitions.hpp"
#include "core/data/string.hpp"
#include "core/data/span.hpp"
#include "core/data/vector.hpp"
#include "core/gfx/backend/dx12/dx12_backend_config.hpp"
#include "core/gfx/common/gfx_constants.hpp"

namespace D3D12MA
{
	class Allocator;
	class Allocation;
} // namespace D3D12MA

struct ID3D12Device;
struct ID3D12GraphicsCommandList4;

namespace brc
{
	struct resource_desc_t;
	struct texture_desc_t;
	struct sampler_desc_t;
	struct swapchain_desc_t;
	struct swapchain_recreate_desc_t;
	struct shader_desc_t;
	struct command_buffer_desc_t;
	struct indirect_signature_desc_t;
	struct queue_desc_t;
	struct shader_blob_t;
	struct command_begin_render_pass_t;
	struct command_begin_render_pass_depth_t;
	struct command_begin_render_pass_depth_only_t;
	struct command_begin_render_pass_swapchain_t;
	struct command_begin_render_pass_swapchain_depth_t;
	struct command_end_render_pass_t;
	struct command_set_scissors_t;
	struct command_set_viewport_t;
	struct command_bind_pipeline_t;
	struct command_bind_pipeline_compute_t;
	struct command_draw_instanced_t;
	struct command_draw_indexed_instanced_t;
	struct command_execute_indirect_t;
	struct command_bind_vertex_buffers_t;
	struct command_bind_index_buffers_t;
	struct command_copy_resource_t;
	struct command_copy_resource_region_t;
	struct command_copy_buffer_to_texture_t;
	struct command_copy_buffer_region_to_texture_t;
	struct command_copy_texture_to_buffer_t;
	struct command_copy_texture_to_texture_t;
	struct command_bind_constants_t;
	struct command_bind_layout_t;
	struct command_bind_layout_compute_t;
	struct command_dispatch_t;
	struct command_barrier_t;
	struct dx12_backend_state_t;

#ifndef BEGIN_DEBUG_EVENT
#ifdef BRC_PROFILE
#define BEGIN_DEBUG_EVENT(backend, CMD_BUF, LABEL) backend->cmd_begin_event(CMD_BUF, LABEL)
#define END_DEBUG_EVENT(backend, CMD_BUF)		   backend->cmd_end_event(CMD_BUF)
#else
#define BEGIN_DEBUG_EVENT(backend, CMD_BUF, LABEL)
#define END_DEBUG_EVENT(backend, CMD_BUF)
#endif
#endif

	/// <summary>
	/// Direct3D 12 graphics backend singleton owning the device, descriptor heaps, queues, command buffers, and GPU resource pools.
	/// Accessible cross-platform via the <see cref="gfx_backend_t"/> alias.
	/// </summary>
	class BRC_API dx12_backend_t final
	{
	public:
		dx12_backend_t()								 = default;
		~dx12_backend_t()								 = default;
		dx12_backend_t(const dx12_backend_t&)			 = delete;
		dx12_backend_t& operator=(const dx12_backend_t&) = delete;

#pragma region lifetime

		/// <summary>Returns the process-wide <see cref="dx12_backend_t"/> singleton instance.</summary>
		inline static dx12_backend_t& get()
		{
			static dx12_backend_t instance = {};

			return instance;
		}

		/// <summary>[Engine Internal] Initializes the DXGI factory, D3D12 device, D3D12MA allocator, descriptor heaps, and default queues.</summary>
		bool init(const dx12_backend_config_t& config = {});

		/// <summary>[Engine Internal] Releases all queues, descriptor heaps, allocator, device, and pools. Caller must wait for GPU idle first.</summary>
		void uninit();

#pragma endregion

#pragma region command submission

		/// <summary>Resets a graphics or compute command buffer and its backing allocator, and binds the global shader-visible descriptor heaps.</summary>
		void reset_command_buffer(gfx_handle_t cmd_buffer);

		/// <summary>Resets a transfer/copy command buffer and its backing allocator without binding descriptor heaps.</summary>
		void reset_command_buffer_transfer(gfx_handle_t cmd_buffer);

		/// <summary>Resolves any GPU timing queries and closes <paramref name="cmd_buffer"/> so it can be submitted via <see cref="submit_commands"/>.</summary>
		void close_command_buffer(gfx_handle_t cmd_buffer);

		/// <summary>Submits up to 32 closed command buffers for execution on <paramref name="queue_t"/>.</summary>
		void submit_commands(gfx_handle_t queue_t, const gfx_handle_t* commands, u8 commands_count);

		/// <summary>Enqueues GPU-side fence waits on <paramref name="queue_t"/> for each semaphore/value pair.</summary>
		void queue_wait(gfx_handle_t queue_t, const gfx_handle_t* semaphores, const u64* semaphore_values, u8 semaphore_count);

		/// <summary>Enqueues GPU-side fence signals on <paramref name="queue_t"/> for each semaphore/value pair once prior work completes.</summary>
		void queue_signal(gfx_handle_t queue_t, const gfx_handle_t* semaphores, const u64* semaphore_values, u8 semaphore_count);

		/// <summary>Presents each swapchain in <paramref name="swapchains"/> according to its configured VSync and tearing flags.</summary>
		void present(const gfx_handle_t* swapchains, u8 swapchain_count);

		/// <summary>Queries and updates the current back-buffer index (0 .. <c>BACK_BUFFER_COUNT - 1</c>) of <paramref name="swapchain_t"/>.</summary>
		u8 get_back_buffer_index(gfx_handle_t swapchain_t);

		/// <summary>Blocks the calling CPU thread until the swapchain's frame-latency waitable object signals (no-op unless waitable swapchains are enabled).</summary>
		void wait_for_swapchain_latency(gfx_handle_t swapchain_t);

#pragma endregion

#pragma region shaders

		/// <summary>
		/// Compiles HLSL (SM 6.6, HLSL 2021) vertex or pixel shader source via DXC into <paramref name="out"/> (and optional embedded root signature into <paramref name="out_layout"/>).
		/// Allocates output buffers with <c>new u8[]</c>; caller must release them with <c>delete[]</c>.
		/// </summary>
		static bool compile_shader_vertex_pixel(u8 stage, const string_t& source, const vector_t<string_t>& defines, const vector_t<string_t>& source_paths, const char* entry_t, span_t<u8>& out, bool compile_layout, span_t<u8>& out_layout);

		/// <summary>
		/// Compiles HLSL (SM 6.6, HLSL 2021) compute shader source via DXC into <paramref name="out"/> (and optional embedded root signature into <paramref name="out_layout"/>).
		/// Allocates output buffers with <c>new u8[]</c>; caller must release them with <c>delete[]</c>.
		/// </summary>
		static bool compile_shader_compute(const string_t& source, const vector_t<string_t>& source_paths, const char* entry_t, span_t<u8>& out, bool compile_layout, span_t<u8>& out_layout);

#pragma endregion

#pragma region resources

		/// <summary>Returns the bindless descriptor heap index of a buffer resource (or its secondary UAV descriptor when <paramref name="use_secondary"/> is true).</summary>
		gpu_index_t get_resource_gpu_index(gfx_handle_t resource_t, bool use_secondary = false);

		/// <summary>Returns the bindless descriptor heap index of view <paramref name="view_index"/> on <paramref name="texture_t"/>.</summary>
		gpu_index_t get_texture_gpu_index(gfx_handle_t texture_t, u8 view_index);

		/// <summary>Returns the backend's currently tracked <see cref="resource_state"/> bitmask for <paramref name="texture_t"/>.</summary>
		u32 get_texture_state(gfx_handle_t texture_t) const;

		/// <summary>Overrides the backend's tracked <see cref="resource_state"/> for <paramref name="texture_t"/> without emitting a barrier (use after external/SDK state transitions).</summary>
		void set_texture_state(gfx_handle_t texture_t, u32 state);

		/// <summary>Returns the bindless sampler descriptor heap index for <paramref name="sampler_t"/>.</summary>
		gpu_index_t get_sampler_gpu_index(gfx_handle_t sampler_t);

		/// <summary>Creates a GPU buffer resource and its bindless descriptor(s). Caller must destroy it via <see cref="destroy_resource"/>.</summary>
		gfx_handle_t create_resource(const resource_desc_t& desc);

		/// <summary>Creates a GPU texture and its requested views. Caller must destroy it via <see cref="destroy_texture"/>.</summary>
		gfx_handle_t create_texture(const texture_desc_t& desc);

		/// <summary>Creates a bindless sampler descriptor. Caller must destroy it via <see cref="destroy_sampler"/>.</summary>
		gfx_handle_t create_sampler(const sampler_desc_t& desc);

		/// <summary>Creates a DXGI swapchain and its back-buffer RTVs. Caller must destroy it via <see cref="destroy_swapchain"/>.</summary>
		gfx_handle_t create_swapchain(const swapchain_desc_t& desc);

		/// <summary>Resizes/reconfigures an existing swapchain and recreates its back-buffer RTVs. Caller must ensure GPU idle on the swapchain first.</summary>
		gfx_handle_t recreate_swapchain(const swapchain_recreate_desc_t& desc);

		/// <summary>Creates a timeline GPU fence/semaphore initialized to 0. Caller must destroy it via <see cref="destroy_semaphore"/>.</summary>
		gfx_handle_t create_semaphore();

		/// <summary>
		/// Creates a graphics or compute pipeline state object from <paramref name="desc"/> and compiled stage <paramref name="blobs"/>, optionally binding <paramref name="existing_layout"/>.
		/// Caller must destroy it via <see cref="destroy_shader"/>.
		/// </summary>
		gfx_handle_t create_shader(const shader_desc_t& desc, span_t<const shader_blob_t> blobs, gfx_handle_t existing_layout = {});

		/// <summary>Creates a command buffer and its paired internal command allocator. Caller must destroy it via <see cref="destroy_command_buffer"/>.</summary>
		gfx_handle_t create_command_buffer(const command_buffer_desc_t& desc);

		/// <summary>Creates a GPU command queue of the requested <see cref="command_type_e"/>. Caller must destroy it via <see cref="destroy_queue"/>.</summary>
		gfx_handle_t create_queue(const queue_desc_t& desc);

		/// <summary>Allocates an empty bind layout handle to configure via <c>bind_layout_add_*</c> and complete with <see cref="finalize_bind_layout"/>.</summary>
		gfx_handle_t create_empty_bind_layout();

		/// <summary>Creates an indirect command signature for <see cref="cmd_execute_indirect"/>. Caller must destroy it via <see cref="destroy_indirect_signature"/>.</summary>
		gfx_handle_t create_indirect_signature(const indirect_signature_desc_t& desc);

		/// <summary>Destroys an indirect command signature created by <see cref="create_indirect_signature"/>.</summary>
		void destroy_indirect_signature(gfx_handle_t sig);

		/// <summary>Appends an inline 32-bit root constant range to the pending bind layout <paramref name="layout"/>.</summary>
		void bind_layout_add_constant(gfx_handle_t layout, u32 count, u32 set, u32 binding_t, u8 shader_stage_visibility);

		/// <summary>Appends an immutable/static sampler to the pending bind layout <paramref name="layout"/>.</summary>
		void bind_layout_add_immutable_sampler(gfx_handle_t layout, u32 set, u32 binding_t, const sampler_desc_t& desc, u8 shader_stage_visibility);

		/// <summary>Serializes and creates the underlying D3D12 root signature from all parameters added since <see cref="create_empty_bind_layout"/>.</summary>
		void finalize_bind_layout(gfx_handle_t id, bool is_compute, bool is_dyn_index, const char* name);

		/// <summary>Destroys a buffer resource and frees its bindless descriptor(s).</summary>
		void destroy_resource(gfx_handle_t id);

		/// <summary>Destroys a texture, all of its views, and any associated shared handle.</summary>
		void destroy_texture(gfx_handle_t id);

		/// <summary>Destroys a sampler and frees its bindless descriptor.</summary>
		void destroy_sampler(gfx_handle_t id);

		/// <summary>Destroys a swapchain and its back-buffer RTVs.</summary>
		void destroy_swapchain(gfx_handle_t id);

		/// <summary>Destroys a timeline semaphore.</summary>
		void destroy_semaphore(gfx_handle_t id);

		/// <summary>Destroys a graphics or compute pipeline state object.</summary>
		void destroy_shader(gfx_handle_t id);

		/// <summary>Destroys a command buffer, its internal command allocator, and any GPU timing resources.</summary>
		void destroy_command_buffer(gfx_handle_t id);

		/// <summary>Destroys a command queue created via <see cref="create_queue"/>.</summary>
		void destroy_queue(gfx_handle_t id);

		/// <summary>Destroys a bind layout / root signature.</summary>
		void destroy_bind_layout(gfx_handle_t id);

		/// <summary>Blocks the calling CPU thread until timeline semaphore <paramref name="id"/> reaches at least <paramref name="value"/>.</summary>
		void wait_semaphore(gfx_handle_t id, u64 value) const;

		/// <summary>Returns the latest timeline value completed on the GPU for semaphore <paramref name="id"/>.</summary>
		u64 get_completed_semaphore_value(gfx_handle_t id) const;

		/// <summary>Maps a CPU-visible or readback buffer resource <paramref name="id"/> and writes its CPU pointer into <paramref name="ptr"/>.</summary>
		void map_resource(gfx_handle_t id, u8*& ptr) const;

		/// <summary>Unmaps a previously mapped buffer resource <paramref name="id"/>.</summary>
		void unmap_resource(gfx_handle_t id) const;

		/// <summary>Rounds <paramref name="size"/> up to the D3D12 texture placement alignment (512 bytes).</summary>
		static u32 align_texture_size(u32 size);

		/// <summary>Rounds <paramref name="size"/> up to the D3D12 texture row-pitch alignment (256 bytes).</summary>
		static u32 align_texture_size_pitch(u32 size);

		/// <summary>
		/// Reads back the resolved GPU execution duration (in microseconds) of <paramref name="cmd_buffer"/> into <paramref name="metric"/>.
		/// Call only after the submitted command buffer has completed on the GPU. Returns false if timings are disabled, unavailable, or already collected.
		/// </summary>
		bool get_timing(gfx_handle_t cmd_buffer, perf_metric_t& metric);

#pragma endregion

#pragma region commands

		/// <summary>Begins a PIX/profiler GPU debug marker region on <paramref name="cmd_list"/> (active when <c>BRC_PROFILE</c> is defined).</summary>
		void cmd_begin_event(gfx_handle_t cmd_list, const char* label);

		/// <summary>Ends the most recently opened GPU debug marker region on <paramref name="cmd_list"/>.</summary>
		void cmd_end_event(gfx_handle_t cmd_list);

		/// <summary>Begins a color-only render pass backed by texture attachments.</summary>
		void cmd_begin_render_pass(gfx_handle_t cmd_list, const command_begin_render_pass_t& command);

		/// <summary>Begins a render pass with texture color attachments and a writable depth-stencil attachment.</summary>
		void cmd_begin_render_pass_depth(gfx_handle_t cmd_list, const command_begin_render_pass_depth_t& command);

		/// <summary>Begins a render pass with texture color attachments and a read-only depth-stencil attachment.</summary>
		void cmd_begin_render_pass_depth_read_only(gfx_handle_t cmd_list, const command_begin_render_pass_depth_t& command);

		/// <summary>Begins a depth-stencil-only render pass with no color attachments.</summary>
		void cmd_begin_render_pass_depth_only(gfx_handle_t cmd_list, const command_begin_render_pass_depth_only_t& command);

		/// <summary>Begins a color-only render pass targeting swapchain back buffers.</summary>
		void cmd_begin_render_pass_swapchain(gfx_handle_t cmd_list, const command_begin_render_pass_swapchain_t& command);

		/// <summary>Begins a render pass targeting swapchain back buffers with a depth-stencil attachment.</summary>
		void cmd_begin_render_pass_swapchain_depth(gfx_handle_t cmd_list, const command_begin_render_pass_swapchain_depth_t& command);

		/// <summary>Ends the active render pass on <paramref name="cmd_list"/>.</summary>
		void cmd_end_render_pass(gfx_handle_t cmd_list, const command_end_render_pass_t& command) const;

		/// <summary>Sets the active scissor rectangle on <paramref name="cmd_list"/>.</summary>
		void cmd_set_scissors(gfx_handle_t cmd_list, const command_set_scissors_t& command) const;

		/// <summary>Sets the active rasterization viewport on <paramref name="cmd_list"/>.</summary>
		void cmd_set_viewport(gfx_handle_t cmd_list, const command_set_viewport_t& command) const;

		/// <summary>Binds a graphics pipeline state object and sets its primitive topology on <paramref name="cmd_list"/>.</summary>
		void cmd_bind_pipeline(gfx_handle_t cmd_list, const command_bind_pipeline_t& command) const;

		/// <summary>Binds a compute pipeline state object on <paramref name="cmd_list"/>.</summary>
		void cmd_bind_pipeline_compute(gfx_handle_t cmd_list, const command_bind_pipeline_compute_t& command) const;

		/// <summary>Records a non-indexed instanced draw call on <paramref name="cmd_list"/>.</summary>
		void cmd_draw_instanced(gfx_handle_t cmd_list, const command_draw_instanced_t& command) const;

		/// <summary>Records an indexed instanced draw call on <paramref name="cmd_list"/>.</summary>
		void cmd_draw_indexed_instanced(gfx_handle_t cmd_list, const command_draw_indexed_instanced_t& command) const;

		/// <summary>Records an indirect draw or dispatch execution on <paramref name="cmd_list"/>.</summary>
		void cmd_execute_indirect(gfx_handle_t cmd_list, const command_execute_indirect_t& command) const;

		/// <summary>Binds a vertex buffer view to an input assembler slot on <paramref name="cmd_list"/>.</summary>
		void cmd_bind_vertex_buffers(gfx_handle_t cmd_list, const command_bind_vertex_buffers_t& command) const;

		/// <summary>Binds an index buffer view on <paramref name="cmd_list"/>.</summary>
		void cmd_bind_index_buffers(gfx_handle_t cmd_list, const command_bind_index_buffers_t& command) const;

		/// <summary>Records a full GPU-to-GPU buffer copy on <paramref name="cmd_list"/>.</summary>
		void cmd_copy_resource(gfx_handle_t cmd_list, const command_copy_resource_t& command) const;

		/// <summary>Records a byte-subrange GPU buffer copy on <paramref name="cmd_list"/>.</summary>
		void cmd_copy_resource_region(gfx_handle_t cmd_list, const command_copy_resource_region_t& command) const;

		/// <summary>Uploads CPU mip buffers through an intermediate staging buffer into a destination texture on <paramref name="cmd_list"/>.</summary>
		void cmd_copy_buffer_to_texture(gfx_handle_t cmd_list, const command_copy_buffer_to_texture_t& command);

		/// <summary>Records a 2D rectangular copy from a staging buffer into a destination texture mip on <paramref name="cmd_list"/>.</summary>
		void cmd_copy_buffer_region_to_texture(gfx_handle_t cmd_list, const command_copy_buffer_region_to_texture_t& command) const;

		/// <summary>Records a texture-to-buffer copy (e.g., for GPU readback) on <paramref name="cmd_list"/>.</summary>
		void cmd_copy_texture_to_buffer(gfx_handle_t cmd_list, const command_copy_texture_to_buffer_t& command) const;

		/// <summary>Records a texture subresource copy between two textures on <paramref name="cmd_list"/>.</summary>
		void cmd_copy_texture_to_texture(gfx_handle_t cmd_list, const command_copy_texture_to_texture_t& command) const;

		/// <summary>Pushes 32-bit root constants to the active graphics root signature on <paramref name="cmd_list"/>.</summary>
		void cmd_bind_constants(gfx_handle_t cmd_list, const command_bind_constants_t& command) const;

		/// <summary>Pushes 32-bit root constants to the active compute root signature on <paramref name="cmd_list"/>.</summary>
		void cmd_bind_constants_compute(gfx_handle_t cmd_list, const command_bind_constants_t& command) const;

		/// <summary>Binds a graphics root signature / bind layout on <paramref name="cmd_list"/>.</summary>
		void cmd_bind_layout(gfx_handle_t cmd_list, const command_bind_layout_t& command) const;

		/// <summary>Binds a compute root signature / bind layout on <paramref name="cmd_list"/>.</summary>
		void cmd_bind_layout_compute(gfx_handle_t cmd_list, const command_bind_layout_compute_t& command) const;

		/// <summary>Records a compute thread-group dispatch on <paramref name="cmd_list"/>.</summary>
		void cmd_dispatch(gfx_handle_t cmd_list, const command_dispatch_t& command) const;

		/// <summary>Records resource state transition and UAV barriers on <paramref name="cmd_list"/> and updates tracked texture states.</summary>
		void cmd_barrier(gfx_handle_t cmd_list, const command_barrier_t& command);

#pragma endregion

#pragma region accessors

		/// <summary>Returns the handle of the engine's primary graphics command queue.</summary>
		inline gfx_handle_t get_queue_gfx() const
		{
			return _queue_graphics;
		}

		/// <summary>Returns the handle of the engine's copy/transfer command queue.</summary>
		inline gfx_handle_t get_queue_transfer() const
		{
			return _queue_transfer;
		}

		/// <summary>Returns the handle of the engine's async compute command queue.</summary>
		inline gfx_handle_t get_queue_compute() const
		{
			return _queue_compute;
		}

		/// <summary>[Engine Internal] Returns the native <c>ID3D12Device</c> pointer for low-level SDK interop (e.g., FidelityFX).</summary>
		ID3D12Device* get_device() const;

		/// <summary>[Engine Internal] Returns the native <c>D3D12MA::Allocator</c> pointer for low-level SDK interop.</summary>
		D3D12MA::Allocator* get_allocator() const;

		/// <summary>[Engine Internal] Returns the underlying <c>D3D12MA::Allocation</c> for buffer resource <paramref name="handle"/>.</summary>
		D3D12MA::Allocation* get_resource_allocation(gfx_handle_t handle) const;

		/// <summary>[Engine Internal] Returns the underlying <c>D3D12MA::Allocation</c> for texture <paramref name="handle"/>.</summary>
		D3D12MA::Allocation* get_texture_allocation(gfx_handle_t handle) const;

		/// <summary>[Engine Internal] Returns the native <c>ID3D12GraphicsCommandList4</c> pointer for command buffer <paramref name="list"/>.</summary>
		ID3D12GraphicsCommandList4* get_gfx_cmd_list(gfx_handle_t list);

#pragma endregion

	private:
		gfx_handle_t create_command_allocator(u8 ctype);
		void		 destroy_command_allocator(gfx_handle_t id);

		dx12_backend_state_t* _state		  = nullptr;
		gfx_handle_t		  _queue_graphics = {};
		gfx_handle_t		  _queue_transfer = {};
		gfx_handle_t		  _queue_compute  = {};
	};
}
