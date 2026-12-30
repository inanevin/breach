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

#include "core/gfx/backend/metal/metal_backend.hpp"
#include "core/gfx/common/barrier_description.hpp"
#include "core/gfx/common/commands.hpp"
#include "core/gfx/common/descriptions.hpp"
#include "core/gfx/common/shader_description.hpp"
#include "core/io/log.hpp"

namespace brc
{
	bool metal_backend_t::init(const metal_backend_config_t& config)
	{
		BRC_ERR("metal_backend_t::init is not implemented yet");
		return false;
	}

	void metal_backend_t::uninit()
	{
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
	}

	void metal_backend_t::queue_signal(gfx_handle_t queue, const gfx_handle_t* semaphores, const u64* semaphore_values, u8 semaphore_count)
	{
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

	bool metal_backend_t::compile_shader_vertex_pixel(u8 stage, const string_t& source, const vector_t<string_t>& defines, const vector_t<string_t>& source_paths, const char* entry, span_t<u8>& out, bool compile_layout, span_t<u8>& out_layout)
	{
		BRC_ERR("metal_backend_t::compile_shader_vertex_pixel is not implemented yet");
		return false;
	}

	bool metal_backend_t::compile_shader_compute(const string_t& source, const vector_t<string_t>& source_paths, const char* entry, span_t<u8>& out, bool compile_layout, span_t<u8>& out_layout)
	{
		BRC_ERR("metal_backend_t::compile_shader_compute is not implemented yet");
		return false;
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
		return {};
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
		return {};
	}

	gfx_handle_t metal_backend_t::create_empty_bind_layout()
	{
		return {};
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
	}

	void metal_backend_t::bind_layout_add_immutable_sampler(gfx_handle_t layout, u32 set, u32 binding, const sampler_desc_t& desc, u8 shader_stage_visibility)
	{
	}

	void metal_backend_t::finalize_bind_layout(gfx_handle_t id, bool is_compute, bool is_dyn_index, const char* name)
	{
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
	}

	void metal_backend_t::destroy_shader(gfx_handle_t id)
	{
	}

	void metal_backend_t::destroy_command_buffer(gfx_handle_t id)
	{
	}

	void metal_backend_t::destroy_queue(gfx_handle_t id)
	{
	}

	void metal_backend_t::destroy_bind_layout(gfx_handle_t id)
	{
	}

	void metal_backend_t::wait_semaphore(gfx_handle_t id, u64 value) const
	{
	}

	u64 metal_backend_t::get_completed_semaphore_value(gfx_handle_t id) const
	{
		return 0;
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
