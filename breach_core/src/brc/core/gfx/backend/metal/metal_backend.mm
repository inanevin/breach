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
#include "core/gfx/backend/metal/metal_shader_blob.hpp"
#include "core/gfx/common/barrier_description.hpp"
#include "core/gfx/common/commands.hpp"
#include "core/gfx/common/descriptions.hpp"
#include "core/gfx/common/shader_description.hpp"
#include "core/gfx/common/texture_buffer.hpp"
#include "core/io/assert.hpp"
#include "core/io/error_reporting.hpp"
#include "core/io/log.hpp"
#include "core/math/math_common.hpp"
#include "core/memory/memory.hpp"
#include "core/memory/memory_tracer.hpp"
#include "core/runtime/engine/engine_threads.hpp"
#include "core/runtime/engine/perf_metrics.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace brc
{
	namespace
	{
		constexpr NSUInteger METAL_COMMAND_QUEUE_MAX_BUFFERS = 256;
		constexpr u32		 METAL_CONSTANT_BUFFER_ALIGNMENT = 256;

		constexpr u8 DEBUG_GROUP_TARGET_CMD_BUF = 0;
		constexpr u8 DEBUG_GROUP_TARGET_RENDER	= 1;
		constexpr u8 DEBUG_GROUP_TARGET_COMPUTE = 2;
		constexpr u8 DEBUG_GROUP_TARGET_BLIT	= 3;

		MTLPixelFormat get_metal_pixel_format(format_e format)
		{
			switch (format)
			{
			case format_e::undefined:
				return MTLPixelFormatInvalid;

			case format_e::r8_sint:
				return MTLPixelFormatR8Sint;
			case format_e::r8_uint:
				return MTLPixelFormatR8Uint;
			case format_e::r8_unorm:
				return MTLPixelFormatR8Unorm;
			case format_e::r8_snorm:
				return MTLPixelFormatR8Snorm;

			case format_e::r8g8_sint:
				return MTLPixelFormatRG8Sint;
			case format_e::r8g8_uint:
				return MTLPixelFormatRG8Uint;
			case format_e::r8g8_unorm:
				return MTLPixelFormatRG8Unorm;
			case format_e::r8g8_snorm:
				return MTLPixelFormatRG8Snorm;

			case format_e::r8g8b8a8_sint:
				return MTLPixelFormatRGBA8Sint;
			case format_e::r8g8b8a8_uint:
				return MTLPixelFormatRGBA8Uint;
			case format_e::r8g8b8a8_unorm:
				return MTLPixelFormatRGBA8Unorm;
			case format_e::r8g8b8a8_snorm:
				return MTLPixelFormatRGBA8Snorm;
			case format_e::r8g8b8a8_srgb:
				return MTLPixelFormatRGBA8Unorm_sRGB;

			case format_e::b8g8r8a8_unorm:
				return MTLPixelFormatBGRA8Unorm;
			case format_e::b8g8r8a8_srgb:
				return MTLPixelFormatBGRA8Unorm_sRGB;

			case format_e::r16_sint:
				return MTLPixelFormatR16Sint;
			case format_e::r16_uint:
				return MTLPixelFormatR16Uint;
			case format_e::r16_unorm:
				return MTLPixelFormatR16Unorm;
			case format_e::r16_snorm:
				return MTLPixelFormatR16Snorm;
			case format_e::r16_sfloat:
				return MTLPixelFormatR16Float;

			case format_e::r16g16_sint:
				return MTLPixelFormatRG16Sint;
			case format_e::r16g16_uint:
				return MTLPixelFormatRG16Uint;
			case format_e::r16g16_unorm:
				return MTLPixelFormatRG16Unorm;
			case format_e::r16g16_snorm:
				return MTLPixelFormatRG16Snorm;
			case format_e::r16g16_sfloat:
				return MTLPixelFormatRG16Float;

			case format_e::r16g16b16a16_sint:
				return MTLPixelFormatRGBA16Sint;
			case format_e::r16g16b16a16_uint:
				return MTLPixelFormatRGBA16Uint;
			case format_e::r16g16b16a16_unorm:
				return MTLPixelFormatRGBA16Unorm;
			case format_e::r16g16b16a16_snorm:
				return MTLPixelFormatRGBA16Snorm;
			case format_e::r16g16b16a16_sfloat:
				return MTLPixelFormatRGBA16Float;

			case format_e::r32_sint:
				return MTLPixelFormatR32Sint;
			case format_e::r32_uint:
				return MTLPixelFormatR32Uint;
			case format_e::r32_sfloat:
				return MTLPixelFormatR32Float;

			case format_e::r32g32_sint:
				return MTLPixelFormatRG32Sint;
			case format_e::r32g32_uint:
				return MTLPixelFormatRG32Uint;
			case format_e::r32g32_sfloat:
				return MTLPixelFormatRG32Float;

			case format_e::r32g32b32_sfloat:
			case format_e::r32g32b32_sint:
			case format_e::r32g32b32_uint:
				return MTLPixelFormatInvalid;

			case format_e::r32g32b32a32_sint:
				return MTLPixelFormatRGBA32Sint;
			case format_e::r32g32b32a32_uint:
				return MTLPixelFormatRGBA32Uint;
			case format_e::r32g32b32a32_sfloat:
				return MTLPixelFormatRGBA32Float;

			case format_e::d32_sfloat:
				return MTLPixelFormatDepth32Float;
			case format_e::d24_unorm_s8_uint:
				return MTLPixelFormatDepth32Float_Stencil8;
			case format_e::d16_unorm:
				return MTLPixelFormatDepth16Unorm;

			case format_e::r11g11b10_sfloat:
				return MTLPixelFormatRG11B10Float;
			case format_e::r10g10b10a2_int:
				return MTLPixelFormatRGB10A2Uint;
			case format_e::r10g10b10a2_unorm:
				return MTLPixelFormatRGB10A2Unorm;
			case format_e::bc3_block_srgb:
				return MTLPixelFormatBC3_RGBA_sRGB;
			case format_e::bc3_block_unorm:
				return MTLPixelFormatBC3_RGBA;
			case format_e::bc7_block_srgb:
				return MTLPixelFormatBC7_RGBAUnorm_sRGB;
			case format_e::bc7_block_unorm:
				return MTLPixelFormatBC7_RGBAUnorm;
			case format_e::bc6h_block_ufloat:
				return MTLPixelFormatBC6H_RGBUfloat;

			default:
				return MTLPixelFormatInvalid;
			}
		}

		MTLVertexFormat get_metal_vertex_format(format_e format)
		{
			switch (format)
			{
			case format_e::r8_sint:
				return MTLVertexFormatChar;
			case format_e::r8_uint:
				return MTLVertexFormatUChar;
			case format_e::r8_unorm:
				return MTLVertexFormatUCharNormalized;
			case format_e::r8_snorm:
				return MTLVertexFormatCharNormalized;

			case format_e::r8g8_sint:
				return MTLVertexFormatChar2;
			case format_e::r8g8_uint:
				return MTLVertexFormatUChar2;
			case format_e::r8g8_unorm:
				return MTLVertexFormatUChar2Normalized;
			case format_e::r8g8_snorm:
				return MTLVertexFormatChar2Normalized;

			case format_e::r8g8b8a8_sint:
				return MTLVertexFormatChar4;
			case format_e::r8g8b8a8_uint:
				return MTLVertexFormatUChar4;
			case format_e::r8g8b8a8_unorm:
				return MTLVertexFormatUChar4Normalized;
			case format_e::r8g8b8a8_snorm:
				return MTLVertexFormatChar4Normalized;

			case format_e::r16_sint:
				return MTLVertexFormatShort;
			case format_e::r16_uint:
				return MTLVertexFormatUShort;
			case format_e::r16_unorm:
				return MTLVertexFormatUShortNormalized;
			case format_e::r16_snorm:
				return MTLVertexFormatShortNormalized;
			case format_e::r16_sfloat:
				return MTLVertexFormatHalf;

			case format_e::r16g16_sint:
				return MTLVertexFormatShort2;
			case format_e::r16g16_uint:
				return MTLVertexFormatUShort2;
			case format_e::r16g16_unorm:
				return MTLVertexFormatUShort2Normalized;
			case format_e::r16g16_snorm:
				return MTLVertexFormatShort2Normalized;
			case format_e::r16g16_sfloat:
				return MTLVertexFormatHalf2;

			case format_e::r16g16b16a16_sint:
				return MTLVertexFormatShort4;
			case format_e::r16g16b16a16_uint:
				return MTLVertexFormatUShort4;
			case format_e::r16g16b16a16_unorm:
				return MTLVertexFormatUShort4Normalized;
			case format_e::r16g16b16a16_snorm:
				return MTLVertexFormatShort4Normalized;
			case format_e::r16g16b16a16_sfloat:
				return MTLVertexFormatHalf4;

			case format_e::r32_sint:
				return MTLVertexFormatInt;
			case format_e::r32_uint:
				return MTLVertexFormatUInt;
			case format_e::r32_sfloat:
				return MTLVertexFormatFloat;

			case format_e::r32g32_sint:
				return MTLVertexFormatInt2;
			case format_e::r32g32_uint:
				return MTLVertexFormatUInt2;
			case format_e::r32g32_sfloat:
				return MTLVertexFormatFloat2;

			case format_e::r32g32b32_sint:
				return MTLVertexFormatInt3;
			case format_e::r32g32b32_uint:
				return MTLVertexFormatUInt3;
			case format_e::r32g32b32_sfloat:
				return MTLVertexFormatFloat3;

			case format_e::r32g32b32a32_sint:
				return MTLVertexFormatInt4;
			case format_e::r32g32b32a32_uint:
				return MTLVertexFormatUInt4;
			case format_e::r32g32b32a32_sfloat:
				return MTLVertexFormatFloat4;

			case format_e::r10g10b10a2_unorm:
				return MTLVertexFormatUInt1010102Normalized;

			default:
				return MTLVertexFormatInvalid;
			}
		}

		MTLPixelFormat get_swapchain_pixel_format(format_e format)
		{
			switch (format)
			{
			case format_e::b8g8r8a8_srgb:
				return MTLPixelFormatBGRA8Unorm_sRGB;
			case format_e::b8g8r8a8_unorm:
				return MTLPixelFormatBGRA8Unorm;
			case format_e::r16g16b16a16_sfloat:
				return MTLPixelFormatRGBA16Float;
			case format_e::r8g8b8a8_srgb:
				BRC_WARN("CAMetalLayer does not support r8g8b8a8_srgb; falling back to b8g8r8a8_srgb");
				return MTLPixelFormatBGRA8Unorm_sRGB;
			case format_e::r8g8b8a8_unorm:
				BRC_WARN("CAMetalLayer does not support r8g8b8a8_unorm; falling back to b8g8r8a8_unorm");
				return MTLPixelFormatBGRA8Unorm;
			default:
				return MTLPixelFormatBGRA8Unorm_sRGB;
			}
		}

		MTLSamplerAddressMode get_sampler_address_mode(address_mode_e mode)
		{
			switch (mode)
			{
			case address_mode_e::repeat:
				return MTLSamplerAddressModeRepeat;
			case address_mode_e::border:
				return MTLSamplerAddressModeClampToBorderColor;
			case address_mode_e::clamp:
				return MTLSamplerAddressModeClampToEdge;
			case address_mode_e::mirrored_repeat:
				return MTLSamplerAddressModeMirrorRepeat;
			case address_mode_e::mirrored_clamp:
				return MTLSamplerAddressModeMirrorClampToEdge;
			default:
				return MTLSamplerAddressModeClampToEdge;
			}
		}

		MTLSamplerMinMagFilter get_sampler_min_mag_filter(sampler_filter_e filter)
		{
			if (filter == sampler_filter_e::nearest)
				return MTLSamplerMinMagFilterNearest;

			return MTLSamplerMinMagFilterLinear;
		}

		MTLSamplerMipFilter get_sampler_mip_filter(sampler_filter_e filter)
		{
			if (filter == sampler_filter_e::nearest)
				return MTLSamplerMipFilterNearest;

			return MTLSamplerMipFilterLinear;
		}

		MTLSamplerBorderColor get_sampler_border_color(sampler_border_e border)
		{
			if (border == sampler_border_e::white)
				return MTLSamplerBorderColorOpaqueWhite;

			return MTLSamplerBorderColorTransparentBlack;
		}

		MTLCompareFunction get_compare_function(compare_op_e op)
		{
			switch (op)
			{
			case compare_op_e::never:
				return MTLCompareFunctionNever;
			case compare_op_e::less:
				return MTLCompareFunctionLess;
			case compare_op_e::equal:
				return MTLCompareFunctionEqual;
			case compare_op_e::lequal:
				return MTLCompareFunctionLessEqual;
			case compare_op_e::greater:
				return MTLCompareFunctionGreater;
			case compare_op_e::nequal:
				return MTLCompareFunctionNotEqual;
			case compare_op_e::gequal:
				return MTLCompareFunctionGreaterEqual;
			case compare_op_e::always:
				return MTLCompareFunctionAlways;
			default:
				return MTLCompareFunctionAlways;
			}
		}

		MTLStencilOperation get_stencil_operation(stencil_op_e op)
		{
			switch (op)
			{
			case stencil_op_e::keep:
				return MTLStencilOperationKeep;
			case stencil_op_e::zero:
				return MTLStencilOperationZero;
			case stencil_op_e::replace:
				return MTLStencilOperationReplace;
			case stencil_op_e::increment_clamp:
				return MTLStencilOperationIncrementClamp;
			case stencil_op_e::decrement_clamp:
				return MTLStencilOperationDecrementClamp;
			case stencil_op_e::invert:
				return MTLStencilOperationInvert;
			case stencil_op_e::increment_wrap:
				return MTLStencilOperationIncrementWrap;
			case stencil_op_e::decrement_wrap:
				return MTLStencilOperationDecrementWrap;
			default:
				return MTLStencilOperationKeep;
			}
		}

		MTLBlendFactor get_metal_blend_factor(blend_factor_e factor)
		{
			switch (factor)
			{
			case blend_factor_e::zero:
				return MTLBlendFactorZero;
			case blend_factor_e::one:
				return MTLBlendFactorOne;
			case blend_factor_e::src_color:
				return MTLBlendFactorSourceColor;
			case blend_factor_e::one_minus_src_color:
				return MTLBlendFactorOneMinusSourceColor;
			case blend_factor_e::dst_color:
				return MTLBlendFactorDestinationColor;
			case blend_factor_e::one_minus_dst_color:
				return MTLBlendFactorOneMinusDestinationColor;
			case blend_factor_e::src_alpha:
				return MTLBlendFactorSourceAlpha;
			case blend_factor_e::one_minus_src_alpha:
				return MTLBlendFactorOneMinusSourceAlpha;
			case blend_factor_e::dst_alpha:
				return MTLBlendFactorDestinationAlpha;
			case blend_factor_e::one_minus_dst_alpha:
				return MTLBlendFactorOneMinusDestinationAlpha;
			default:
				return MTLBlendFactorZero;
			}
		}

		MTLBlendOperation get_metal_blend_op(blend_op_e op)
		{
			switch (op)
			{
			case blend_op_e::add:
				return MTLBlendOperationAdd;
			case blend_op_e::subtract:
				return MTLBlendOperationSubtract;
			case blend_op_e::reverse_subtract:
				return MTLBlendOperationReverseSubtract;
			case blend_op_e::min:
				return MTLBlendOperationMin;
			case blend_op_e::max:
				return MTLBlendOperationMax;
			default:
				return MTLBlendOperationAdd;
			}
		}

		MTLColorWriteMask get_metal_color_write_mask(bitmask_t<u8> comp_flags)
		{
			MTLColorWriteMask mask = MTLColorWriteMaskNone;

			if (comp_flags.is_set(color_comp_flags_e::ccf_red))
				mask |= MTLColorWriteMaskRed;

			if (comp_flags.is_set(color_comp_flags_e::ccf_green))
				mask |= MTLColorWriteMaskGreen;

			if (comp_flags.is_set(color_comp_flags_e::ccf_blue))
				mask |= MTLColorWriteMaskBlue;

			if (comp_flags.is_set(color_comp_flags_e::ccf_alpha))
				mask |= MTLColorWriteMaskAlpha;

			return mask;
		}

		MTLPrimitiveType get_metal_primitive_type(topology_e topo)
		{
			switch (topo)
			{
			case topology_e::point_list:
				return MTLPrimitiveTypePoint;
			case topology_e::line_list:
				return MTLPrimitiveTypeLine;
			case topology_e::line_strip:
				return MTLPrimitiveTypeLineStrip;
			case topology_e::triangle_list:
				return MTLPrimitiveTypeTriangle;
			case topology_e::triangle_strip:
				return MTLPrimitiveTypeTriangleStrip;
			case topology_e::triangle_fan:
			default:
				return MTLPrimitiveTypeTriangle;
			}
		}

		MTLPrimitiveTopologyClass get_metal_topology_class(topology_e topo)
		{
			switch (topo)
			{
			case topology_e::point_list:
				return MTLPrimitiveTopologyClassPoint;
			case topology_e::line_list:
			case topology_e::line_strip:
				return MTLPrimitiveTopologyClassLine;
			case topology_e::triangle_list:
			case topology_e::triangle_strip:
			case topology_e::triangle_fan:
			default:
				return MTLPrimitiveTopologyClassTriangle;
			}
		}

		MTLCullMode get_metal_cull_mode(cull_mode_e cm)
		{
			switch (cm)
			{
			case cull_mode_e::front:
				return MTLCullModeFront;
			case cull_mode_e::back:
				return MTLCullModeBack;
			case cull_mode_e::none:
			default:
				return MTLCullModeNone;
			}
		}

		MTLWinding get_metal_winding(front_face_e front)
		{
			return front == front_face_e::ccw ? MTLWindingCounterClockwise : MTLWindingClockwise;
		}

		MTLTriangleFillMode get_metal_fill_mode(fill_mode_e fill)
		{
			return fill == fill_mode_e::wireframe ? MTLTriangleFillModeLines : MTLTriangleFillModeFill;
		}

		MTLLoadAction get_metal_load_action(load_op_e op)
		{
			switch (op)
			{
			case load_op_e::load:
				return MTLLoadActionLoad;
			case load_op_e::clear:
				return MTLLoadActionClear;
			case load_op_e::dont_care:
			case load_op_e::none:
			default:
				return MTLLoadActionDontCare;
			}
		}

		MTLStoreAction get_metal_store_action(store_op_e op)
		{
			switch (op)
			{
			case store_op_e::store:
				return MTLStoreActionStore;
			case store_op_e::dont_care:
			case store_op_e::none:
			default:
				return MTLStoreActionDontCare;
			}
		}

		bool equals_ignore_case(const char* a, const char* b)
		{
			if (a == nullptr || b == nullptr)
				return false;

			while (*a != '\0' && *b != '\0')
			{
				const int ca = std::tolower(static_cast<unsigned char>(*a));
				const int cb = std::tolower(static_cast<unsigned char>(*b));

				if (ca != cb)
					return false;

				++a;
				++b;
			}

			return *a == '\0' && *b == '\0';
		}

		bool match_vertex_semantic(const vertex_input_t& inp, const char* reflected_semantic)
		{
			char expected[64] = {};
			std::snprintf(expected, sizeof(expected), "%s%u", inp.name, static_cast<unsigned>(inp.index));

			if (equals_ignore_case(expected, reflected_semantic))
				return true;

			if (inp.index == 0 && equals_ignore_case(inp.name, reflected_semantic))
				return true;

			return false;
		}

		id<MTLFunction> load_metal_function(id<MTLDevice> device, const metal_shader_blob_view_t& view, const char* debug_name)
		{
			dispatch_data_t lib_data = dispatch_data_create(view.metallib_data, static_cast<size_t>(view.metallib_size), dispatch_get_main_queue(), DISPATCH_DATA_DESTRUCTOR_DEFAULT);

			NSError*	   error = nil;
			id<MTLLibrary> lib	 = [device newLibraryWithData:lib_data error:&error];

			if (lib == nil)
			{
				const char* err_str = error != nil && error.localizedDescription != nil ? error.localizedDescription.UTF8String : "unknown error";
				BRC_ERR("failed to create MTLLibrary for {0}: {1}", debug_name, err_str);
				return nil;
			}

			NSString*		entry = [NSString stringWithUTF8String:view.entry_name];
			id<MTLFunction> fn	  = [lib newFunctionWithName:entry];

			if (fn == nil && lib.functionNames.count > 0)
				fn = [lib newFunctionWithName:lib.functionNames.firstObject];

			if (fn == nil)
				BRC_ERR("failed to resolve Metal function {0} in library {1}", view.entry_name, debug_name);

			return fn;
		}

		MTLTextureType get_backing_texture_type(const texture_desc_t& desc)
		{
			if (desc.flags.is_set(texture_flags_e::tf_is_1d))
				return desc.array_length > 1 ? MTLTextureType1DArray : MTLTextureType1D;
			else if (desc.flags.is_set(texture_flags_e::tf_is_3d))
				return MTLTextureType3D;

			if (desc.samples > 1)
				return desc.array_length > 1 ? MTLTextureType2DMultisampleArray : MTLTextureType2DMultisample;

			return desc.array_length > 1 ? MTLTextureType2DArray : MTLTextureType2D;
		}

		MTLTextureType get_view_texture_type(const texture_desc_t& desc, const view_desc_t& view, u32 slice_count)
		{
			if (view.is_cubemap != 0)
				return slice_count > 6 ? MTLTextureTypeCubeArray : MTLTextureTypeCube;

			if (desc.flags.is_set(texture_flags_e::tf_is_1d))
				return desc.array_length > 1 ? MTLTextureType1DArray : MTLTextureType1D;
			else if (desc.flags.is_set(texture_flags_e::tf_is_3d))
				return MTLTextureType3D;

			if (desc.samples > 1)
				return desc.array_length > 1 ? MTLTextureType2DMultisampleArray : MTLTextureType2DMultisample;

			return desc.array_length > 1 ? MTLTextureType2DArray : MTLTextureType2D;
		}

		void write_buffer_descriptor(IRDescriptorTableEntry* entry, id<MTLBuffer> buffer, u32 size)
		{
			const IRBufferView view = {
				.buffer						 = buffer,
				.bufferOffset				 = 0,
				.bufferSize					 = static_cast<uint64_t>(size),
				.textureBufferView			 = nil,
				.textureViewOffsetInElements = 0,
				.typedBuffer				 = false,
			};

			IRDescriptorTableSetBufferView(entry, &view);
		}

		void apply_render_viewport(id<MTLRenderCommandEncoder> enc, const command_set_viewport_t& command)
		{
			const MTLViewport vp = {
				.originX = static_cast<double>(command.x),
				.originY = static_cast<double>(command.y),
				.width	 = static_cast<double>(command.width),
				.height	 = static_cast<double>(command.height),
				.znear	 = static_cast<double>(command.min_depth),
				.zfar	 = static_cast<double>(command.max_depth),
			};

			[enc setViewport:vp];
		}

		void apply_render_scissor(id<MTLRenderCommandEncoder> enc, NSUInteger max_w, NSUInteger max_h, const command_set_scissors_t& command)
		{
			const NSUInteger x = std::min<NSUInteger>(static_cast<NSUInteger>(command.x), max_w);
			const NSUInteger y = std::min<NSUInteger>(static_cast<NSUInteger>(command.y), max_h);
			const NSUInteger w = std::min<NSUInteger>(static_cast<NSUInteger>(command.width), max_w - x);
			const NSUInteger h = std::min<NSUInteger>(static_cast<NSUInteger>(command.height), max_h - y);

			const MTLScissorRect rect = {
				.x		= x,
				.y		= y,
				.width	= w,
				.height = h,
			};

			[enc setScissorRect:rect];
		}

		void end_active_encoder(metal_command_buffer_t& cb)
		{
			if (cb.active_encoder == metal_encoder_kind_e::render)
			{
				if (cb.render_enc != nil)
				{
					if (cb.queue_fence != nil)
						[cb.render_enc updateFence:cb.queue_fence afterStages:MTLRenderStageFragment];

					[cb.render_enc endEncoding];
					cb.render_enc = nil;
				}
			}
			else if (cb.active_encoder == metal_encoder_kind_e::compute)
			{
				if (cb.compute_enc != nil)
				{
					if (cb.queue_fence != nil)
						[cb.compute_enc updateFence:cb.queue_fence];

					[cb.compute_enc endEncoding];
					cb.compute_enc = nil;
				}
			}
			else if (cb.active_encoder == metal_encoder_kind_e::blit)
			{
				if (cb.blit_enc != nil)
				{
					if (cb.queue_fence != nil)
						[cb.blit_enc updateFence:cb.queue_fence];

					[cb.blit_enc endEncoding];
					cb.blit_enc = nil;
				}
			}

			cb.active_encoder	   = metal_encoder_kind_e::none;
			cb.render_pass_skipped = false;
			cb.depth_read_only	   = false;
		}

		id<MTLBlitCommandEncoder> ensure_blit_encoder(metal_command_buffer_t& cb)
		{
			if (cb.active_encoder == metal_encoder_kind_e::blit && cb.blit_enc != nil)
				return cb.blit_enc;

			end_active_encoder(cb);
			BRC_ASSERT(cb.cmd_buf != nil);

			cb.blit_enc		  = [cb.cmd_buf blitCommandEncoder];
			cb.active_encoder = metal_encoder_kind_e::blit;
			BRC_ASSERT(cb.blit_enc != nil);

			if (cb.queue_fence != nil)
				[cb.blit_enc waitForFence:cb.queue_fence];

			return cb.blit_enc;
		}

		id<MTLComputeCommandEncoder> ensure_compute_encoder(metal_backend_state_t& state, metal_command_buffer_t& cb)
		{
			if (cb.active_encoder == metal_encoder_kind_e::compute && cb.compute_enc != nil)
				return cb.compute_enc;

			end_active_encoder(cb);
			BRC_ASSERT(cb.cmd_buf != nil);

			cb.compute_enc	  = [cb.cmd_buf computeCommandEncoder];
			cb.active_encoder = metal_encoder_kind_e::compute;
			BRC_ASSERT(cb.compute_enc != nil);

			if (cb.queue_fence != nil)
				[cb.compute_enc waitForFence:cb.queue_fence];

			[cb.compute_enc setBuffer:state.heap_gpu_buffer.get_buffer() offset:0 atIndex:kIRDescriptorHeapBindPoint];
			[cb.compute_enc setBuffer:state.heap_gpu_sampler.get_buffer() offset:0 atIndex:kIRSamplerHeapBindPoint];

			cb.compute_constants_dirty = true;
			cb.compute_pipeline_dirty  = true;

			return cb.compute_enc;
		}

		void configure_depth_stencil_attachment(MTLRenderPassDescriptor* rpd, const metal_texture_t& depth_txt, const render_pass_depth_stencil_attachment_t& ds_att)
		{
			const metal_texture_view_t& depth_view = depth_txt.views[ds_att.view_index];
			BRC_ASSERT(depth_view.type == static_cast<u8>(view_type_e::depth_stencil));

			rpd.depthAttachment.texture		= depth_txt.ptr;
			rpd.depthAttachment.level		= static_cast<NSUInteger>(depth_view.base_mip_level);
			rpd.depthAttachment.slice		= static_cast<NSUInteger>(depth_view.base_arr_level);
			rpd.depthAttachment.loadAction	= get_metal_load_action(ds_att.depth_load_op);
			rpd.depthAttachment.storeAction = get_metal_store_action(ds_att.depth_store_op);
			rpd.depthAttachment.clearDepth	= static_cast<double>(ds_att.clear_depth);

			if (depth_txt.metal_format == MTLPixelFormatDepth32Float_Stencil8)
			{
				rpd.stencilAttachment.texture	   = depth_txt.ptr;
				rpd.stencilAttachment.level		   = static_cast<NSUInteger>(depth_view.base_mip_level);
				rpd.stencilAttachment.slice		   = static_cast<NSUInteger>(depth_view.base_arr_level);
				rpd.stencilAttachment.loadAction   = get_metal_load_action(ds_att.stencil_load_op);
				rpd.stencilAttachment.storeAction  = get_metal_store_action(ds_att.stencil_store_op);
				rpd.stencilAttachment.clearStencil = static_cast<uint32_t>(ds_att.clear_stencil);
			}
		}

		void begin_render_pass_common(metal_backend_state_t& state, metal_command_buffer_t& cb, MTLRenderPassDescriptor* rpd, NSUInteger width, NSUInteger height, bool depth_read_only)
		{
			end_active_encoder(cb);
			BRC_ASSERT(cb.cmd_buf != nil);

			cb.render_enc = [cb.cmd_buf renderCommandEncoderWithDescriptor:rpd];
			BRC_ASSERT(cb.render_enc != nil);

			cb.active_encoder	   = metal_encoder_kind_e::render;
			cb.render_pass_width   = width;
			cb.render_pass_height  = height;
			cb.depth_read_only	   = depth_read_only;
			cb.render_pass_skipped = false;
			cb.bound_gfx_pipeline  = {};
			cb.gfx_constants_dirty = true;

			if (cb.queue_fence != nil)
				[cb.render_enc waitForFence:cb.queue_fence beforeStages:MTLRenderStageVertex | MTLRenderStageFragment];

			if (cb.has_viewport)
				apply_render_viewport(cb.render_enc, cb.cached_viewport);

			if (cb.has_scissor)
				apply_render_scissor(cb.render_enc, width, height, cb.cached_scissor);

			id<MTLBuffer> res_heap = state.heap_gpu_buffer.get_buffer();
			id<MTLBuffer> smp_heap = state.heap_gpu_sampler.get_buffer();

			[cb.render_enc setVertexBuffer:res_heap offset:0 atIndex:kIRDescriptorHeapBindPoint];
			[cb.render_enc setVertexBuffer:smp_heap offset:0 atIndex:kIRSamplerHeapBindPoint];
			[cb.render_enc setFragmentBuffer:res_heap offset:0 atIndex:kIRDescriptorHeapBindPoint];
			[cb.render_enc setFragmentBuffer:smp_heap offset:0 atIndex:kIRSamplerHeapBindPoint];

			for (u8 s = 0; s < metal_command_buffer_t::MAX_VERTEX_SLOTS; s++)
			{
				const metal_bound_vertex_buffer_t& vb = cb.vertex_buffers[s];

				if (!vb.bound || vb.buffer.is_null())
					continue;

				const metal_resource_t& res = state.resources.get(vb.buffer);
				[cb.render_enc setVertexBuffer:res.ptr offset:static_cast<NSUInteger>(vb.offset) attributeStride:static_cast<NSUInteger>(vb.stride) atIndex:static_cast<NSUInteger>(kIRVertexBufferBindPoint + s)];
			}
		}

		id<MTLSamplerState> create_metal_sampler_state(id<MTLDevice> device, const sampler_desc_t& desc, const char* fallback_label)
		{
			const bool		 is_aniso  = desc.min_filter == sampler_filter_e::anisotropic || desc.mag_filter == sampler_filter_e::anisotropic;
			const NSUInteger max_aniso = is_aniso ? std::clamp<NSUInteger>(desc.anisotropy == 0 ? 1u : desc.anisotropy, 1u, 16u) : 1u;

			MTLSamplerDescriptor* smp_desc	= [[MTLSamplerDescriptor alloc] init];
			smp_desc.minFilter				= get_sampler_min_mag_filter(desc.min_filter);
			smp_desc.magFilter				= get_sampler_min_mag_filter(desc.mag_filter);
			smp_desc.mipFilter				= get_sampler_mip_filter(desc.mip_filter);
			smp_desc.sAddressMode			= get_sampler_address_mode(desc.address_u);
			smp_desc.tAddressMode			= get_sampler_address_mode(desc.address_v);
			smp_desc.rAddressMode			= get_sampler_address_mode(desc.address_w);
			smp_desc.borderColor			= get_sampler_border_color(desc.border);
			smp_desc.maxAnisotropy			= max_aniso;
			smp_desc.lodMinClamp			= desc.min_lod;
			smp_desc.lodMaxClamp			= desc.max_lod;
			smp_desc.normalizedCoordinates	= YES;
			smp_desc.compareFunction		= desc.use_compare ? get_compare_function(desc.compare) : MTLCompareFunctionNever;
			smp_desc.supportArgumentBuffers = YES;

			const char* label = desc.debug_name[0] != '\0' ? desc.debug_name : fallback_label;
			if (label != nullptr)
				smp_desc.label = [NSString stringWithUTF8String:label];

			return [device newSamplerStateWithDescriptor:smp_desc];
		}

		struct metal_top_level_ab_t
		{
			u32 constants[constant_max] = {};
			u64 static_sampler_table_va = 0;
		};

		static_assert(offsetof(metal_top_level_ab_t, static_sampler_table_va) == sizeof(u32) * constant_max);
		static_assert(sizeof(metal_top_level_ab_t) == sizeof(u32) * constant_max + sizeof(u64));

		void flush_gfx_constants(const metal_backend_state_t& state, metal_command_buffer_t& cb)
		{
			if (!cb.gfx_constants_dirty || cb.render_enc == nil)
				return;

			metal_top_level_ab_t ab = {};
			BRC_MEMCPY(ab.constants, cb.gfx_root_constants, sizeof(ab.constants));

			if (!cb.bound_gfx_layout.is_null())
				ab.static_sampler_table_va = state.bind_layouts.get(cb.bound_gfx_layout).static_sampler_table_gpu_va;

			[cb.render_enc setVertexBytes:&ab length:sizeof(ab) atIndex:kIRArgumentBufferBindPoint];
			[cb.render_enc setFragmentBytes:&ab length:sizeof(ab) atIndex:kIRArgumentBufferBindPoint];
			cb.gfx_constants_dirty = false;
		}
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

		std::lock_guard<std::mutex> lock(residency_mutex);
		[residency_set addAllocation:allocation];
		residency_dirty = true;
	}

	void metal_backend_state_t::remove_residency_allocation(id<MTLAllocation> allocation)
	{
		if (allocation == nil || residency_set == nil)
			return;

		std::lock_guard<std::mutex> lock(residency_mutex);
		[residency_set removeAllocation:allocation];
		residency_dirty = true;
	}

	void metal_backend_state_t::commit_residency_if_dirty()
	{
		if (residency_set == nil)
			return;

		std::lock_guard<std::mutex> lock(residency_mutex);

		if (!residency_dirty)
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

			_state->resources.reserve(config.resource_initial_capacity);
			_state->textures.reserve(config.texture_initial_capacity);
			_state->samplers.reserve(config.sampler_initial_capacity);
			_state->swapchains.reserve(config.swapchain_initial_capacity);
			_state->queues.reserve(config.queue_initial_capacity);
			_state->semaphores.reserve(config.semaphore_initial_capacity);
			_state->shaders.reserve(config.shader_initial_capacity);
			_state->command_buffers.reserve(config.command_buffer_initial_capacity);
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

			BRC_ASSERT(_state->resources.empty());
			BRC_ASSERT(_state->textures.empty());
			BRC_ASSERT(_state->samplers.empty());
			BRC_ASSERT(_state->swapchains.empty());
			BRC_ASSERT(_state->semaphores.empty());
			BRC_ASSERT(_state->shaders.empty());
			BRC_ASSERT(_state->command_buffers.empty());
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
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t& cb = _state->command_buffers.get(cmd_buffer);
			end_active_encoder(cb);

			const gfx_handle_t queue_handle = cb.type == command_type_e::compute ? _queue_compute : (cb.type == command_type_e::transfer ? _queue_transfer : _queue_graphics);
			metal_queue_t&	   q			= _state->queues.get(queue_handle);

			cb.cmd_buf	   = [q.ptr commandBuffer];
			cb.queue_fence = q.sync_fence;
			BRC_ASSERT(cb.cmd_buf != nil);

			if (cb.debug_name[0] != '\0')
				cb.cmd_buf.label = [NSString stringWithUTF8String:cb.debug_name];

			for (u8 s = 0; s < metal_command_buffer_t::MAX_VERTEX_SLOTS; s++)
				cb.vertex_buffers[s] = {};

			cb.index_buffer			   = {};
			cb.index_buffer_offset	   = 0;
			cb.index_size			   = 4;
			cb.bound_gfx_layout		   = {};
			cb.bound_compute_layout	   = {};
			cb.bound_gfx_pipeline	   = {};
			cb.bound_compute_pipeline  = {};
			cb.cached_viewport		   = {};
			cb.cached_scissor		   = {};
			cb.render_pass_width	   = 0;
			cb.render_pass_height	   = 0;
			cb.debug_group_depth	   = 0;
			cb.has_viewport			   = false;
			cb.has_scissor			   = false;
			cb.render_pass_skipped	   = false;
			cb.depth_read_only		   = false;
			cb.gfx_constants_dirty	   = true;
			cb.compute_constants_dirty = true;
			cb.compute_pipeline_dirty  = true;
			BRC_MEMSET(cb.gfx_root_constants, 0, sizeof(cb.gfx_root_constants));
			BRC_MEMSET(cb.compute_root_constants, 0, sizeof(cb.compute_root_constants));
		}
	}

	void metal_backend_t::reset_command_buffer_transfer(gfx_handle_t cmd_buffer)
	{
		reset_command_buffer(cmd_buffer);
	}

	void metal_backend_t::close_command_buffer(gfx_handle_t cmd_buffer)
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t& cb = _state->command_buffers.get(cmd_buffer);
			end_active_encoder(cb);

			while (cb.debug_group_depth > 0)
			{
				cb.debug_group_depth--;

				if (cb.debug_group_targets[cb.debug_group_depth] == DEBUG_GROUP_TARGET_CMD_BUF && cb.cmd_buf != nil)
					[cb.cmd_buf popDebugGroup];
			}
		}
	}

	void metal_backend_t::submit_commands(gfx_handle_t queue, const gfx_handle_t* commands, u8 commands_count)
	{
		if (commands_count == 0)
			return;

		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			_state->commit_residency_if_dirty();
			metal_queue_t& q = _state->queues.get(queue);

			for (u8 i = 0; i < commands_count; i++)
			{
				metal_command_buffer_t& cb = _state->command_buffers.get(commands[i]);
				BRC_ASSERT(cb.cmd_buf != nil);
				BRC_ASSERT(cb.active_encoder == metal_encoder_kind_e::none);
				BRC_ASSERT(cb.queue_fence == q.sync_fence);

				if (q.serial_event != nil)
					[cb.cmd_buf encodeSignalEvent:q.serial_event value:++q.serial_value];

				[cb.cmd_buf commit];

				if (cb.record_timings)
				{
					cb.submitted_cmd_buf = cb.cmd_buf;
					cb.timings_collected = false;
				}
				else
				{
					cb.submitted_cmd_buf = nil;
				}

				cb.cmd_buf = nil;
			}
		}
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

			if (q.sync_fence != nil && q.sync_scratch != nil)
			{
				id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
				BRC_ASSERT(blit != nil);
				[blit waitForFence:q.sync_fence];
				[blit fillBuffer:q.sync_scratch range:NSMakeRange(0, 4) value:0];
				[blit updateFence:q.sync_fence];
				[blit endEncoding];
			}

			if (q.serial_event != nil)
				[cb encodeSignalEvent:q.serial_event value:++q.serial_value];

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

			if (q.serial_event != nil && q.serial_value > 0)
				[cb encodeWaitForEvent:q.serial_event value:q.serial_value];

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
		if (swapchain_count == 0)
			return;

		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_queue_t&		 q	= _state->queues.get(_queue_graphics);
			id<MTLCommandBuffer> cb = [q.ptr commandBuffer];
			BRC_ASSERT(cb != nil);

			if (q.serial_event != nil && q.serial_value > 0)
				[cb encodeWaitForEvent:q.serial_event value:q.serial_value];

			for (u8 i = 0; i < swapchain_count; i++)
			{
				metal_swapchain_t& swp = _state->swapchains.get(swapchains[i]);

				if (swp.current_drawable != nil)
				{
					[cb presentDrawable:swp.current_drawable];
					swp.current_drawable = nil;
				}

				swp.submitted_frame++;

				if (swp.latency_event != nil)
					[cb encodeSignalEvent:swp.latency_event value:swp.submitted_frame];

				swp.image_index = static_cast<u8>((swp.image_index + 1u) % BACK_BUFFER_COUNT);
			}

			[cb commit];
		}
	}

	u8 metal_backend_t::get_back_buffer_index(gfx_handle_t swapchain)
	{
		BRC_ASSERT(_state != nullptr);

		const metal_swapchain_t& swp = _state->swapchains.get(swapchain);
		return swp.image_index;
	}

	void metal_backend_t::wait_for_swapchain_latency(gfx_handle_t swapchain)
	{
		BRC_ASSERT(_state != nullptr);

		const metal_swapchain_t& swp = _state->swapchains.get(swapchain);

		if (swp.latency_event == nil || swp.submitted_frame < FRAME_LATENCY)
			return;

		const u64 target = swp.submitted_frame - FRAME_LATENCY + 1u;

		while (swp.latency_event.signaledValue < target)
			[swp.latency_event waitUntilSignaledValue:target timeoutMS:UINT64_MAX];
	}

	gpu_index_t metal_backend_t::get_resource_gpu_index(gfx_handle_t resource, bool use_secondary)
	{
		BRC_ASSERT(_state != nullptr);

		const metal_resource_t& r = _state->resources.get(resource);

		if (r.descriptor_index.is_null())
			return NULL_GPU_INDEX;

		if (use_secondary)
			return _state->descriptors.get(r.descriptor_index_secondary).index;

		return _state->descriptors.get(r.descriptor_index).index;
	}

	gpu_index_t metal_backend_t::get_texture_gpu_index(gfx_handle_t texture, u8 view_index)
	{
		BRC_ASSERT(_state != nullptr);

		const metal_texture_t& t = _state->textures.get(texture);
		BRC_ASSERT(t.view_count > view_index);
		BRC_ASSERT(!t.views[view_index].handle.is_null());

		return _state->descriptors.get(t.views[view_index].handle).index;
	}

	u32 metal_backend_t::get_texture_state(gfx_handle_t texture) const
	{
		BRC_ASSERT(_state != nullptr);

		const metal_texture_t& t = _state->textures.get(texture);
		return t.state;
	}

	void metal_backend_t::set_texture_state(gfx_handle_t texture, u32 state)
	{
		BRC_ASSERT(_state != nullptr);

		metal_texture_t& t = _state->textures.get(texture);
		t.state			   = state;
	}

	gpu_index_t metal_backend_t::get_sampler_gpu_index(gfx_handle_t sampler)
	{
		BRC_ASSERT(_state != nullptr);

		const metal_sampler_t& s = _state->samplers.get(sampler);
		return _state->descriptors.get(s.descriptor_index).index;
	}

	gfx_handle_t metal_backend_t::create_resource(const resource_desc_t& desc)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			const u32 aligned_size = ALIGN_SIZE_POW(desc.size, METAL_CONSTANT_BUFFER_ALIGNMENT);
			const u32 res_size	   = desc.flags.is_set(resource_flags_e::rf_constant_buffer) ? aligned_size : desc.size;
			const u32 alloc_size   = res_size == 0 ? 16u : res_size;

			MTLResourceOptions options = MTLResourceStorageModeShared;
			bool			   is_vram = false;

			if (desc.flags.is_set(resource_flags_e::rf_gpu_only))
			{
				options = MTLResourceStorageModePrivate;
				is_vram = true;
			}
			else if (desc.flags.is_set(resource_flags_e::rf_cpu_visible))
			{
				options = MTLResourceStorageModeShared | MTLResourceCPUCacheModeWriteCombined;
			}
			else if (desc.flags.is_set(resource_flags_e::rf_readback))
			{
				options = MTLResourceStorageModeShared;
			}

			id<MTLBuffer> buffer = [_state->device newBufferWithLength:static_cast<NSUInteger>(alloc_size) options:options];
			BRC_ASSERT(buffer != nil);

			if (buffer == nil)
			{
				BRC_ERR("failed to create Metal buffer {0} ({1} bytes)", desc.debug_name, alloc_size);
				return {};
			}

			buffer.label = [NSString stringWithUTF8String:desc.debug_name];

			const gfx_handle_t id  = _state->resources.add();
			metal_resource_t&  res = _state->resources.get(id);
			res.ptr				   = buffer;
			res.size			   = res_size;
			res.is_vram			   = is_vram;

			_state->add_residency_allocation(res.ptr);

			BRC_MEMTRACE_ALLOC((__bridge void*)res.ptr, res.size);

			if (res.is_vram)
				perf_metrics_t::get().add_vram_usage_bytes(res.size);

			if (desc.flags.is_set(resource_flags_e::rf_constant_buffer))
			{
				res.descriptor_index	= _state->descriptors.add();
				descriptor_handle_t& dh = _state->descriptors.get(res.descriptor_index);
				dh						= _state->heap_gpu_buffer.get_heap_handle_block(1);
				write_buffer_descriptor(_state->heap_gpu_buffer.get_entry(dh.index), res.ptr, res.size);
			}
			else
			{
				if (desc.flags.is_set(resource_flags_e::rf_storage_buffer))
				{
					res.descriptor_index	= _state->descriptors.add();
					descriptor_handle_t& dh = _state->descriptors.get(res.descriptor_index);
					dh						= _state->heap_gpu_buffer.get_heap_handle_block(1);
					write_buffer_descriptor(_state->heap_gpu_buffer.get_entry(dh.index), res.ptr, res.size);
				}

				if (desc.flags.is_set(resource_flags_e::rf_gpu_write))
				{
					if (res.descriptor_index.is_null())
					{
						res.descriptor_index	= _state->descriptors.add();
						descriptor_handle_t& dh = _state->descriptors.get(res.descriptor_index);
						dh						= _state->heap_gpu_buffer.get_heap_handle_block(1);
						write_buffer_descriptor(_state->heap_gpu_buffer.get_entry(dh.index), res.ptr, res.size);
					}
					else
					{
						res.descriptor_index_secondary = _state->descriptors.add();
						descriptor_handle_t& dh		   = _state->descriptors.get(res.descriptor_index_secondary);
						dh							   = _state->heap_gpu_buffer.get_heap_handle_block(1);
						write_buffer_descriptor(_state->heap_gpu_buffer.get_entry(dh.index), res.ptr, res.size);
					}
				}
			}

			return id;
		}
	}

	gfx_handle_t metal_backend_t::create_texture(const texture_desc_t& desc)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			const bool			 is_depth		= desc.flags.is_set(texture_flags_e::tf_depth_texture) || desc.flags.is_set(texture_flags_e::tf_stencil_texture);
			const format_e		 backing_brc	= is_depth ? desc.depth_stencil_format : desc.texture_format;
			const MTLPixelFormat backing_format = get_metal_pixel_format(backing_brc);
			BRC_ASSERT(backing_format != MTLPixelFormatInvalid);

			const MTLTextureType backing_type = get_backing_texture_type(desc);
			const u8			 array_len	  = desc.flags.is_set(texture_flags_e::tf_is_3d) ? 1u : desc.array_length;

			MTLTextureUsage usage = MTLTextureUsageUnknown;

			if (desc.flags.is_set(texture_flags_e::tf_sampled) || desc.flags.is_set(texture_flags_e::tf_sampled_outside_fragment))
				usage |= MTLTextureUsageShaderRead;

			if (desc.flags.is_set(texture_flags_e::tf_render_target) || is_depth)
				usage |= MTLTextureUsageRenderTarget;

			if (desc.flags.is_set(texture_flags_e::tf_gpu_write))
			{
				usage |= MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

				if (backing_format == MTLPixelFormatR32Uint || backing_format == MTLPixelFormatR32Sint)
					usage |= MTLTextureUsageShaderAtomic;
			}

			if (desc.flags.is_set(texture_flags_e::tf_cubemap) || (!is_depth && desc.view_count > 1))
				usage |= MTLTextureUsagePixelFormatView;

			MTLTextureDescriptor* mtl_desc = [[MTLTextureDescriptor alloc] init];
			mtl_desc.textureType		   = backing_type;
			mtl_desc.pixelFormat		   = backing_format;
			mtl_desc.width				   = static_cast<NSUInteger>(desc.size.x);
			mtl_desc.height				   = desc.flags.is_set(texture_flags_e::tf_is_1d) ? 1u : static_cast<NSUInteger>(desc.size.y);
			mtl_desc.depth				   = desc.flags.is_set(texture_flags_e::tf_is_3d) ? static_cast<NSUInteger>(desc.array_length) : 1u;
			mtl_desc.mipmapLevelCount	   = static_cast<NSUInteger>(desc.mip_levels);
			mtl_desc.sampleCount		   = static_cast<NSUInteger>(desc.samples);
			mtl_desc.arrayLength		   = static_cast<NSUInteger>(array_len);
			mtl_desc.storageMode		   = MTLStorageModePrivate;
			mtl_desc.usage				   = usage;

			id<MTLTexture> texture = [_state->device newTextureWithDescriptor:mtl_desc];
			BRC_ASSERT(texture != nil);

			if (texture == nil)
			{
				BRC_ERR("failed to create Metal texture {0} ({1}x{2})", desc.debug_name, desc.size.x, desc.size.y);
				return {};
			}

			texture.label = [NSString stringWithUTF8String:desc.debug_name];

			const gfx_handle_t id  = _state->textures.add();
			metal_texture_t&   txt = _state->textures.get(id);
			txt.ptr				   = texture;
			txt.metal_format	   = backing_format;
			txt.brc_format		   = backing_brc;
			txt.allocated_size	   = static_cast<u64>(texture.allocatedSize);
			txt.state			   = desc.initial_states;
			txt.view_count		   = desc.view_count;
			txt.mip_levels		   = desc.mip_levels;
			txt.array_length	   = array_len;
			txt.is_depth		   = is_depth;

			_state->add_residency_allocation(txt.ptr);

			BRC_MEMTRACE_ALLOC((__bridge void*)txt.ptr, txt.allocated_size);
			perf_metrics_t::get().add_vram_usage_bytes(txt.allocated_size);

			for (u8 i = 0; i < txt.view_count; i++)
			{
				const view_desc_t&	  view			  = desc.views[i];
				metal_texture_view_t& v				  = txt.views[i];
				const u32			  base_level	  = view.base_arr_level;
				const u32			  remaining_level = view.level_count == 0 ? (static_cast<u32>(array_len) - base_level) : view.level_count;
				const u32			  base_mip		  = view.base_mip_level;
				const u32			  remaining_mip	  = view.mip_count == 0 ? (static_cast<u32>(desc.mip_levels) - base_mip) : view.mip_count;

				v.type			 = static_cast<u8>(view.type);
				v.base_arr_level = static_cast<u8>(base_level);
				v.level_count	 = static_cast<u8>(remaining_level);
				v.base_mip_level = static_cast<u8>(base_mip);
				v.mip_count		 = static_cast<u8>(remaining_mip);
				v.read_only		 = view.read_only;

				if (view.type == view_type_e::sampled || view.type == view_type_e::gpu_write)
				{
					const MTLTextureType view_type	  = get_view_texture_type(desc, view, remaining_level);
					const u32			 view_mips	  = view.type == view_type_e::gpu_write ? 1u : remaining_mip;
					const bool			 is_identical = view_type == backing_type && base_mip == 0 && view_mips == desc.mip_levels && base_level == 0 && remaining_level == array_len;

					if (is_identical)
					{
						v.view_texture = txt.ptr;
					}
					else
					{
						v.view_texture = [txt.ptr newTextureViewWithPixelFormat:backing_format textureType:view_type levels:NSMakeRange(base_mip, view_mips) slices:NSMakeRange(base_level, remaining_level)];
						BRC_ASSERT(v.view_texture != nil);
					}

					v.handle				= _state->descriptors.add();
					descriptor_handle_t& dh = _state->descriptors.get(v.handle);
					dh						= _state->heap_gpu_buffer.get_heap_handle_block(1);
					IRDescriptorTableSetTexture(_state->heap_gpu_buffer.get_entry(dh.index), v.view_texture, 0.0f, 0);
				}
			}

			return id;
		}
	}

	gfx_handle_t metal_backend_t::create_sampler(const sampler_desc_t& desc)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			id<MTLSamplerState> sampler = create_metal_sampler_state(_state->device, desc, "sampler");
			BRC_ASSERT(sampler != nil);

			if (sampler == nil)
			{
				BRC_ERR("failed to create Metal sampler {0}", desc.debug_name);
				return {};
			}

			const gfx_handle_t id	= _state->samplers.add();
			metal_sampler_t&   smp	= _state->samplers.get(id);
			smp.ptr					= sampler;
			smp.descriptor_index	= _state->descriptors.add();
			descriptor_handle_t& dh = _state->descriptors.get(smp.descriptor_index);
			dh						= _state->heap_gpu_sampler.get_heap_handle_block(1);

			IRDescriptorTableSetSampler(_state->heap_gpu_sampler.get_entry(dh.index), smp.ptr, desc.lod_bias);

			return id;
		}
	}

	gfx_handle_t metal_backend_t::create_swapchain(const swapchain_desc_t& desc)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);
		BRC_ASSERT(desc.os_handle != nullptr);

		@autoreleasepool
		{
			CAMetalLayer* layer = (__bridge CAMetalLayer*)desc.os_handle;

			if (layer == nil)
			{
				BRC_ERR("failed to create Metal swapchain: null CAMetalLayer");
				return {};
			}

			const MTLPixelFormat pixel_format = get_swapchain_pixel_format(desc.format);
			const bool			 vsync_on	  = desc.flags.is_set(swapchain_flags_e::sf_vsync_every_v_blank) || desc.flags.is_set(swapchain_flags_e::sf_vsync_every_2v_blank);
			const u16			 width		  = desc.size.x == 0 ? 4u : desc.size.x;
			const u16			 height		  = desc.size.y == 0 ? 4u : desc.size.y;

			[CATransaction begin];
			[CATransaction setDisableActions:YES];
			layer.device			   = _state->device;
			layer.pixelFormat		   = pixel_format;
			layer.framebufferOnly	   = YES;
			layer.maximumDrawableCount = BACK_BUFFER_COUNT;
			layer.drawableSize		   = CGSizeMake(static_cast<CGFloat>(width), static_cast<CGFloat>(height));
			layer.displaySyncEnabled   = vsync_on ? YES : NO;
			[CATransaction commit];

			const gfx_handle_t id  = _state->swapchains.add();
			metal_swapchain_t& swp = _state->swapchains.get(id);
			swp.layer			   = layer;
			swp.metal_format	   = pixel_format;
			swp.latency_event	   = [_state->device newSharedEvent];
			swp.submitted_frame	   = 0;
			swp.image_index		   = 0;

			if (desc.flags.is_set(swapchain_flags_e::sf_vsync_every_v_blank))
				swp.vsync = 1;
			else if (desc.flags.is_set(swapchain_flags_e::sf_vsync_every_2v_blank))
				swp.vsync = 2;
			else
				swp.vsync = 0;

			if (swp.latency_event != nil)
				swp.latency_event.signaledValue = 0;

			const u64 bpp = pixel_format == MTLPixelFormatRGBA16Float ? 8ull : 4ull;
			swp.size	  = static_cast<u64>(width) * static_cast<u64>(height) * bpp * BACK_BUFFER_COUNT;
			BRC_MEMTRACE_ALLOC((__bridge void*)swp.layer, swp.size);
			perf_metrics_t::get().add_vram_usage_bytes(swp.size);

			return id;
		}
	}

	gfx_handle_t metal_backend_t::recreate_swapchain(const swapchain_recreate_desc_t& desc)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_swapchain_t& swp = _state->swapchains.get(desc.swapchain);
			swp.current_drawable   = nil;

			BRC_MEMTRACE_DEALLOC((__bridge void*)swp.layer);
			perf_metrics_t::get().subtract_vram_usage_bytes(swp.size);

			const bool vsync_on = desc.flags.is_set(swapchain_flags_e::sf_vsync_every_v_blank) || desc.flags.is_set(swapchain_flags_e::sf_vsync_every_2v_blank);
			const u16  width	= desc.size.x == 0 ? 4u : desc.size.x;
			const u16  height	= desc.size.y == 0 ? 4u : desc.size.y;

			if (desc.flags.is_set(swapchain_flags_e::sf_vsync_every_v_blank))
				swp.vsync = 1;
			else if (desc.flags.is_set(swapchain_flags_e::sf_vsync_every_2v_blank))
				swp.vsync = 2;
			else
				swp.vsync = 0;

			[CATransaction begin];
			[CATransaction setDisableActions:YES];
			swp.layer.drawableSize		 = CGSizeMake(static_cast<CGFloat>(width), static_cast<CGFloat>(height));
			swp.layer.displaySyncEnabled = vsync_on ? YES : NO;
			[CATransaction commit];

			const u64 bpp = swp.metal_format == MTLPixelFormatRGBA16Float ? 8ull : 4ull;
			swp.size	  = static_cast<u64>(width) * static_cast<u64>(height) * bpp * BACK_BUFFER_COUNT;
			BRC_MEMTRACE_ALLOC((__bridge void*)swp.layer, swp.size);
			perf_metrics_t::get().add_vram_usage_bytes(swp.size);

			return desc.swapchain;
		}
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
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);
		BRC_ASSERT(!existing_layout.is_null());

		@autoreleasepool
		{
			const shader_blob_t* compute_blob  = nullptr;
			const shader_blob_t* vertex_blob   = nullptr;
			const shader_blob_t* fragment_blob = nullptr;

			for (size_t i = 0; i < blobs.size; ++i)
			{
				if (blobs.data[i].stage == shader_stage_e::compute)
					compute_blob = &blobs.data[i];
				else if (blobs.data[i].stage == shader_stage_e::vertex)
					vertex_blob = &blobs.data[i];
				else if (blobs.data[i].stage == shader_stage_e::fragment)
					fragment_blob = &blobs.data[i];
			}

			if (compute_blob != nullptr)
			{
				metal_shader_blob_view_t cs_view = {};

				if (!parse_metal_shader_blob({compute_blob->data.data, compute_blob->data.size}, cs_view))
				{
					BRC_ERR("failed to parse Metal compute shader blob for {0}", desc.debug_name);
					return {};
				}

				id<MTLFunction> cs_fn = load_metal_function(_state->device, cs_view, desc.debug_name);

				if (cs_fn == nil)
					return {};

				MTLComputePipelineDescriptor* cpd = [[MTLComputePipelineDescriptor alloc] init];
				cpd.computeFunction				  = cs_fn;
				cpd.label						  = [NSString stringWithUTF8String:desc.debug_name];

				NSError*					error = nil;
				id<MTLComputePipelineState> pso	  = [_state->device newComputePipelineStateWithDescriptor:cpd options:MTLPipelineOptionNone reflection:nil error:&error];

				if (pso == nil)
				{
					const char* err_str = error != nil && error.localizedDescription != nil ? error.localizedDescription.UTF8String : "unknown error";
					BRC_ERR("failed to create Metal compute PSO {0}: {1}", desc.debug_name, err_str);
					return {};
				}

				const gfx_handle_t id = _state->shaders.add();
				metal_shader_t&	   sh = _state->shaders.get(id);
				sh.compute_pso		  = pso;
				sh.is_compute		  = true;
				sh.tg_size[0]		  = cs_view.header->tg_size[0] == 0 ? 1u : cs_view.header->tg_size[0];
				sh.tg_size[1]		  = cs_view.header->tg_size[1] == 0 ? 1u : cs_view.header->tg_size[1];
				sh.tg_size[2]		  = cs_view.header->tg_size[2] == 0 ? 1u : cs_view.header->tg_size[2];

				return id;
			}

			if (vertex_blob == nullptr)
			{
				BRC_ERR("Metal graphics shader {0} has no vertex stage blob", desc.debug_name);
				return {};
			}

			metal_shader_blob_view_t vs_view = {};

			if (!parse_metal_shader_blob({vertex_blob->data.data, vertex_blob->data.size}, vs_view))
			{
				BRC_ERR("failed to parse Metal vertex shader blob for {0}", desc.debug_name);
				return {};
			}

			id<MTLFunction> vs_fn = load_metal_function(_state->device, vs_view, desc.debug_name);

			if (vs_fn == nil)
				return {};

			id<MTLFunction> fs_fn = nil;

			if (fragment_blob != nullptr)
			{
				metal_shader_blob_view_t fs_view = {};

				if (!parse_metal_shader_blob({fragment_blob->data.data, fragment_blob->data.size}, fs_view))
				{
					BRC_ERR("failed to parse Metal fragment shader blob for {0}", desc.debug_name);
					return {};
				}

				fs_fn = load_metal_function(_state->device, fs_view, desc.debug_name);

				if (fs_fn == nil)
					return {};
			}

			MTLRenderPipelineDescriptor* rpd = [[MTLRenderPipelineDescriptor alloc] init];
			rpd.label						 = [NSString stringWithUTF8String:desc.debug_name];
			rpd.vertexFunction				 = vs_fn;
			rpd.fragmentFunction			 = fs_fn;
			rpd.rasterSampleCount			 = static_cast<NSUInteger>(desc.samples == 0 ? 1u : desc.samples);
			rpd.alphaToCoverageEnabled		 = desc.flags.is_set(shader_flags_e::shf_enable_alpha_to_cov) ? YES : NO;
			rpd.inputPrimitiveTopology		 = get_metal_topology_class(desc.topo);

			if (vs_view.header->vertex_input_count > 0)
			{
				MTLVertexDescriptor* vdesc												  = [MTLVertexDescriptor vertexDescriptor];
				bool				 used_slots[metal_command_buffer_t::MAX_VERTEX_SLOTS] = {};

				for (u32 r = 0; r < vs_view.header->vertex_input_count; ++r)
				{
					const metal_shader_vertex_input_t& reflected = vs_view.vertex_inputs[r];
					const vertex_input_t*			   matched	 = nullptr;

					for (u8 i = 0; i < desc.input_count; ++i)
					{
						if (match_vertex_semantic(desc.inputs[i], reflected.semantic))
						{
							matched = &desc.inputs[i];
							break;
						}
					}

					if (matched == nullptr)
					{
						BRC_ERR("Metal shader {0}: vertex input semantic '{1}' not found in shader_desc_t", desc.debug_name, reflected.semantic);
						return {};
					}

					const MTLVertexFormat vfmt = get_metal_vertex_format(matched->format);
					BRC_ASSERT(vfmt != MTLVertexFormatInvalid);
					BRC_ASSERT(matched->location < metal_command_buffer_t::MAX_VERTEX_SLOTS);

					const NSUInteger attr_index				 = static_cast<NSUInteger>(kIRStageInAttributeStartIndex + reflected.attribute_index);
					const NSUInteger buf_index				 = static_cast<NSUInteger>(kIRVertexBufferBindPoint + matched->location);
					vdesc.attributes[attr_index].format		 = vfmt;
					vdesc.attributes[attr_index].offset		 = static_cast<NSUInteger>(matched->offset);
					vdesc.attributes[attr_index].bufferIndex = buf_index;
					used_slots[matched->location]			 = true;
				}

				for (u8 s = 0; s < metal_command_buffer_t::MAX_VERTEX_SLOTS; ++s)
				{
					if (!used_slots[s])
						continue;

					const NSUInteger buf_index			  = static_cast<NSUInteger>(kIRVertexBufferBindPoint + s);
					vdesc.layouts[buf_index].stride		  = MTLBufferLayoutStrideDynamic;
					vdesc.layouts[buf_index].stepFunction = MTLVertexStepFunctionPerVertex;
					vdesc.layouts[buf_index].stepRate	  = 1;
				}

				rpd.vertexDescriptor = vdesc;
			}

			for (u8 i = 0; i < desc.attachment_count; ++i)
			{
				const shader_color_attachment_t&			att	 = desc.attachments[i];
				MTLRenderPipelineColorAttachmentDescriptor* catt = rpd.colorAttachments[i];
				catt.pixelFormat								 = get_metal_pixel_format(att.format);
				catt.blendingEnabled							 = att.blend_attachment.blend_enabled ? YES : NO;
				catt.sourceRGBBlendFactor						 = get_metal_blend_factor(att.blend_attachment.src_color_blend_factor);
				catt.destinationRGBBlendFactor					 = get_metal_blend_factor(att.blend_attachment.dst_color_blend_factor);
				catt.rgbBlendOperation							 = get_metal_blend_op(att.blend_attachment.color_blend_op);
				catt.sourceAlphaBlendFactor						 = get_metal_blend_factor(att.blend_attachment.src_alpha_blend_factor);
				catt.destinationAlphaBlendFactor				 = get_metal_blend_factor(att.blend_attachment.dst_alpha_blend_factor);
				catt.alphaBlendOperation						 = get_metal_blend_op(att.blend_attachment.alpha_blend_op);
				catt.writeMask									 = get_metal_color_write_mask(att.blend_attachment.color_comp_flags);
			}

			const MTLPixelFormat depth_format = get_metal_pixel_format(desc.depth_stencil_desc.attachment_format);

			if (depth_format != MTLPixelFormatInvalid)
			{
				rpd.depthAttachmentPixelFormat = depth_format;

				if (depth_format == MTLPixelFormatDepth32Float_Stencil8)
					rpd.stencilAttachmentPixelFormat = depth_format;
			}

			NSError*				   error = nil;
			id<MTLRenderPipelineState> pso	 = [_state->device newRenderPipelineStateWithDescriptor:rpd error:&error];

			if (pso == nil)
			{
				const char* err_str = error != nil && error.localizedDescription != nil ? error.localizedDescription.UTF8String : "unknown error";
				BRC_ERR("failed to create Metal render PSO {0}: {1}", desc.debug_name, err_str);
				return {};
			}

			id<MTLDepthStencilState> ds_state	 = nil;
			id<MTLDepthStencilState> ds_state_ro = nil;
			const bool				 has_ds		 = depth_format != MTLPixelFormatInvalid;

			if (has_ds)
			{
				const bool depth_test	  = desc.depth_stencil_desc.flags.is_set(depth_stencil_flags_e::dsf_depth_test);
				const bool depth_write	  = desc.depth_stencil_desc.flags.is_set(depth_stencil_flags_e::dsf_depth_write);
				const bool enable_stencil = desc.depth_stencil_desc.flags.is_set(depth_stencil_flags_e::dsf_enable_stencil);

				MTLDepthStencilDescriptor* dsd = [[MTLDepthStencilDescriptor alloc] init];
				dsd.depthCompareFunction	   = depth_test ? get_compare_function(desc.depth_stencil_desc.depth_compare) : MTLCompareFunctionAlways;
				dsd.depthWriteEnabled		   = (depth_test && depth_write) ? YES : NO;

				if (enable_stencil)
				{
					MTLStencilDescriptor* front		= [[MTLStencilDescriptor alloc] init];
					front.stencilFailureOperation	= get_stencil_operation(desc.depth_stencil_desc.front_stencil_state.fail_op);
					front.depthFailureOperation		= get_stencil_operation(desc.depth_stencil_desc.front_stencil_state.depth_fail_op);
					front.depthStencilPassOperation = get_stencil_operation(desc.depth_stencil_desc.front_stencil_state.pass_op);
					front.stencilCompareFunction	= get_compare_function(desc.depth_stencil_desc.front_stencil_state.compare_op);
					front.readMask					= desc.depth_stencil_desc.stencil_compare_mask;
					front.writeMask					= desc.depth_stencil_desc.stencil_write_mask;

					MTLStencilDescriptor* back	   = [[MTLStencilDescriptor alloc] init];
					back.stencilFailureOperation   = get_stencil_operation(desc.depth_stencil_desc.back_stencil_state.fail_op);
					back.depthFailureOperation	   = get_stencil_operation(desc.depth_stencil_desc.back_stencil_state.depth_fail_op);
					back.depthStencilPassOperation = get_stencil_operation(desc.depth_stencil_desc.back_stencil_state.pass_op);
					back.stencilCompareFunction	   = get_compare_function(desc.depth_stencil_desc.back_stencil_state.compare_op);
					back.readMask				   = desc.depth_stencil_desc.stencil_compare_mask;
					back.writeMask				   = desc.depth_stencil_desc.stencil_write_mask;

					dsd.frontFaceStencil = front;
					dsd.backFaceStencil	 = back;
				}

				ds_state = [_state->device newDepthStencilStateWithDescriptor:dsd];

				if (depth_test && depth_write)
				{
					dsd.depthWriteEnabled = NO;
					ds_state_ro			  = [_state->device newDepthStencilStateWithDescriptor:dsd];
				}
				else
				{
					ds_state_ro = ds_state;
				}
			}

			const gfx_handle_t id = _state->shaders.add();
			metal_shader_t&	   sh = _state->shaders.get(id);
			sh.render_pso		  = pso;
			sh.depth_stencil	  = ds_state;
			sh.depth_stencil_ro	  = ds_state_ro;
			sh.primitive_type	  = get_metal_primitive_type(desc.topo);
			sh.cull_mode		  = get_metal_cull_mode(desc.cull);
			sh.front_winding	  = get_metal_winding(desc.front);
			sh.fill_mode		  = get_metal_fill_mode(desc.fill);
			sh.depth_bias		  = desc.depth_bias_constant;
			sh.depth_bias_slope	  = desc.depth_bias_slope;
			sh.depth_bias_clamp	  = desc.depth_bias_clamp;
			sh.is_compute		  = false;
			sh.needs_draw_params  = (vs_view.header->flags & METAL_SHADER_BLOB_FLAG_DRAW_PARAM) != 0;
			sh.has_depth_stencil  = has_ds;

			return id;
		}
	}

	gfx_handle_t metal_backend_t::create_command_buffer(const command_buffer_desc_t& desc)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		const gfx_handle_t		id = _state->command_buffers.add();
		metal_command_buffer_t& cb = _state->command_buffers.get(id);
		cb.type					   = desc.type;
		cb.record_timings		   = desc.record_timings;
		cb.timings_collected	   = true;

		const size_t name_len = std::min<size_t>(std::strlen(desc.debug_name), sizeof(cb.debug_name) - 1);
		BRC_MEMCPY(cb.debug_name, desc.debug_name, name_len);
		cb.debug_name[name_len] = '\0';

		switch (desc.type)
		{
		case command_type_e::graphics:
			cb.gpu_timing_queue = gpu_timing_queue_e::graphics;
			break;
		case command_type_e::compute:
			cb.gpu_timing_queue = gpu_timing_queue_e::compute;
			break;
		case command_type_e::transfer:
			cb.gpu_timing_queue = gpu_timing_queue_e::transfer;
			break;
		}

		return id;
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

		const gfx_handle_t queue_id = _state->queues.add();
		metal_queue_t&	   q		= _state->queues.get(queue_id);
		q.ptr						= queue;
		q.sync_fence				= [_state->device newFence];
		q.sync_scratch				= [_state->device newBufferWithLength:16 options:MTLResourceStorageModePrivate];
		q.serial_event				= [_state->device newEvent];
		q.serial_value				= 0;
		q.type						= desc.type;

		BRC_ASSERT(q.sync_fence != nil && q.sync_scratch != nil && q.serial_event != nil);

		@autoreleasepool
		{
			id<MTLCommandBuffer>	  init_cb = [q.ptr commandBuffer];
			id<MTLBlitCommandEncoder> blit	  = [init_cb blitCommandEncoder];
			[blit fillBuffer:q.sync_scratch range:NSMakeRange(0, 4) value:0];
			[blit updateFence:q.sync_fence];
			[blit endEncoding];
			[init_cb encodeSignalEvent:q.serial_event value:++q.serial_value];
			[init_cb commit];
		}

		return queue_id;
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

		@autoreleasepool
		{
			metal_bind_layout_t& bl = _state->bind_layouts.get(layout);
			BRC_ASSERT(!bl.finalized);
			BRC_ASSERT(bl.static_sampler_count < metal_bind_layout_t::MAX_STATIC_SAMPLERS);
			BRC_ASSERT(binding == bl.static_sampler_count);

			id<MTLSamplerState> sampler = create_metal_sampler_state(_state->device, desc, "static_sampler");
			BRC_ASSERT(sampler != nil);

			if (sampler == nil)
			{
				BRC_ERR("failed to create Metal static sampler at binding {0}", binding);
				return;
			}

			bl.static_samplers[bl.static_sampler_count]			= sampler;
			bl.static_sampler_lod_bias[bl.static_sampler_count] = desc.lod_bias;
			bl.static_sampler_count++;
		}
	}

	void metal_backend_t::finalize_bind_layout(gfx_handle_t layout_id, bool is_compute, bool is_dyn_index, const char* name)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_bind_layout_t& bl = _state->bind_layouts.get(layout_id);
			bl.is_compute			= is_compute;
			bl.is_dyn_indexed		= is_dyn_index;

			if (bl.static_sampler_count > 0)
			{
				const NSUInteger table_size = static_cast<NSUInteger>(bl.static_sampler_count) * sizeof(IRDescriptorTableEntry);
				id<MTLBuffer>	 table		= [_state->device newBufferWithLength:table_size options:MTLResourceStorageModeShared];
				BRC_ASSERT(table != nil);

				if (table != nil)
				{
					table.label = [NSString stringWithFormat:@"%s_static_samplers", name != nullptr ? name : "bind_layout"];

					auto* entries = static_cast<IRDescriptorTableEntry*>(table.contents);
					BRC_MEMSET(entries, 0, table_size);

					for (u8 i = 0; i < bl.static_sampler_count; i++)
						IRDescriptorTableSetSampler(&entries[i], bl.static_samplers[i], bl.static_sampler_lod_bias[i]);

					bl.static_sampler_table		   = table;
					bl.static_sampler_table_gpu_va = table.gpuAddress;
					_state->add_residency_allocation(bl.static_sampler_table);
				}
			}

			bl.finalized = true;
		}
	}

	void metal_backend_t::destroy_resource(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_resource_t& res = _state->resources.get(id);

		BRC_MEMTRACE_DEALLOC((__bridge void*)res.ptr);

		if (res.is_vram)
			perf_metrics_t::get().subtract_vram_usage_bytes(res.size);

		if (!res.descriptor_index.is_null())
		{
			const descriptor_handle_t& dh = _state->descriptors.get(res.descriptor_index);
			_state->heap_gpu_buffer.remove_handle(dh);
			_state->descriptors.remove(res.descriptor_index);
			res.descriptor_index = {};
		}

		if (!res.descriptor_index_secondary.is_null())
		{
			const descriptor_handle_t& dh = _state->descriptors.get(res.descriptor_index_secondary);
			_state->heap_gpu_buffer.remove_handle(dh);
			_state->descriptors.remove(res.descriptor_index_secondary);
			res.descriptor_index_secondary = {};
		}

		_state->remove_residency_allocation(res.ptr);
		res.ptr = nil;
		_state->resources.remove(id);
	}

	void metal_backend_t::destroy_texture(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_texture_t& txt = _state->textures.get(id);

		BRC_MEMTRACE_DEALLOC((__bridge void*)txt.ptr);
		perf_metrics_t::get().subtract_vram_usage_bytes(txt.allocated_size);

		for (u8 i = 0; i < txt.view_count; i++)
		{
			metal_texture_view_t& v = txt.views[i];

			if (!v.handle.is_null())
			{
				const descriptor_handle_t& dh = _state->descriptors.get(v.handle);
				_state->heap_gpu_buffer.remove_handle(dh);
				_state->descriptors.remove(v.handle);
				v.handle = {};
			}

			v.view_texture = nil;
		}

		_state->remove_residency_allocation(txt.ptr);
		txt.ptr = nil;
		_state->textures.remove(id);
	}

	void metal_backend_t::destroy_sampler(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_sampler_t&		   smp = _state->samplers.get(id);
		const descriptor_handle_t& dh  = _state->descriptors.get(smp.descriptor_index);
		_state->heap_gpu_sampler.remove_handle(dh);
		_state->descriptors.remove(smp.descriptor_index);
		smp.ptr = nil;
		_state->samplers.remove(id);
	}

	void metal_backend_t::destroy_swapchain(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_swapchain_t& swp = _state->swapchains.get(id);

		BRC_MEMTRACE_DEALLOC((__bridge void*)swp.layer);
		perf_metrics_t::get().subtract_vram_usage_bytes(swp.size);

		swp.current_drawable = nil;
		swp.latency_event	 = nil;
		swp.layer			 = nil;
		_state->swapchains.remove(id);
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
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_shader_t& sh	= _state->shaders.get(id);
		sh.render_pso		= nil;
		sh.compute_pso		= nil;
		sh.depth_stencil	= nil;
		sh.depth_stencil_ro = nil;
		_state->shaders.remove(id);
	}

	void metal_backend_t::destroy_command_buffer(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(id);
		end_active_encoder(cb);
		cb.cmd_buf			 = nil;
		cb.submitted_cmd_buf = nil;
		cb.queue_fence		 = nil;
		_state->command_buffers.remove(id);
	}

	void metal_backend_t::destroy_queue(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_queue_t& q = _state->queues.get(id);

		if (q.ptr != nil && _state->residency_set != nil)
			[q.ptr removeResidencySet:_state->residency_set];

		q.sync_fence   = nil;
		q.sync_scratch = nil;
		q.serial_event = nil;
		q.serial_value = 0;
		q.ptr		   = nil;
		_state->queues.remove(id);
	}

	void metal_backend_t::destroy_bind_layout(gfx_handle_t id)
	{
		BRC_ASSERT(!BRC_IS_RENDER_RUNNING() || BRC_IS_RENDER_THREAD());
		BRC_ASSERT(_state != nullptr);

		metal_bind_layout_t& bl = _state->bind_layouts.get(id);

		if (bl.static_sampler_table != nil)
		{
			_state->remove_residency_allocation(bl.static_sampler_table);
			bl.static_sampler_table		   = nil;
			bl.static_sampler_table_gpu_va = 0;
		}

		for (u8 i = 0; i < bl.static_sampler_count; i++)
			bl.static_samplers[i] = nil;

		bl.static_sampler_count = 0;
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
		BRC_ASSERT(_state != nullptr);

		const metal_resource_t& res = _state->resources.get(id);
		BRC_ASSERT(res.ptr != nil);
		ptr = static_cast<u8*>(res.ptr.contents);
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
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_buffer);

		if (!cb.record_timings || cb.timings_collected || cb.submitted_cmd_buf == nil)
			return false;

		if (cb.submitted_cmd_buf.status != MTLCommandBufferStatusCompleted)
			return false;

		const double gpu_start = cb.submitted_cmd_buf.GPUStartTime;
		const double gpu_end   = cb.submitted_cmd_buf.GPUEndTime;

		if (gpu_end <= gpu_start)
			return false;

		metric.value		 = static_cast<i64>((gpu_end - gpu_start) * 1000000.0);
		metric.queue		 = cb.gpu_timing_queue;
		cb.timings_collected = true;

		return true;
	}

	void metal_backend_t::cmd_begin_event(gfx_handle_t cmd_list, const char* label)
	{
#ifdef BRC_PROFILE
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);

		if (cb.cmd_buf == nil || label == nullptr || cb.debug_group_depth >= metal_command_buffer_t::MAX_DEBUG_GROUP_DEPTH)
			return;

		@autoreleasepool
		{
			NSString* ns_label = [NSString stringWithUTF8String:label];

			if (cb.active_encoder == metal_encoder_kind_e::render && cb.render_enc != nil)
			{
				[cb.render_enc pushDebugGroup:ns_label];
				cb.debug_group_targets[cb.debug_group_depth++] = DEBUG_GROUP_TARGET_RENDER;
			}
			else if (cb.active_encoder == metal_encoder_kind_e::compute && cb.compute_enc != nil)
			{
				[cb.compute_enc pushDebugGroup:ns_label];
				cb.debug_group_targets[cb.debug_group_depth++] = DEBUG_GROUP_TARGET_COMPUTE;
			}
			else if (cb.active_encoder == metal_encoder_kind_e::blit && cb.blit_enc != nil)
			{
				[cb.blit_enc pushDebugGroup:ns_label];
				cb.debug_group_targets[cb.debug_group_depth++] = DEBUG_GROUP_TARGET_BLIT;
			}
			else
			{
				[cb.cmd_buf pushDebugGroup:ns_label];
				cb.debug_group_targets[cb.debug_group_depth++] = DEBUG_GROUP_TARGET_CMD_BUF;
			}
		}
#endif
	}

	void metal_backend_t::cmd_end_event(gfx_handle_t cmd_list)
	{
#ifdef BRC_PROFILE
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);

		if (cb.debug_group_depth == 0)
			return;

		const u8 target = cb.debug_group_targets[--cb.debug_group_depth];

		if (target == DEBUG_GROUP_TARGET_RENDER && cb.render_enc != nil)
			[cb.render_enc popDebugGroup];
		else if (target == DEBUG_GROUP_TARGET_COMPUTE && cb.compute_enc != nil)
			[cb.compute_enc popDebugGroup];
		else if (target == DEBUG_GROUP_TARGET_BLIT && cb.blit_enc != nil)
			[cb.blit_enc popDebugGroup];
		else if (target == DEBUG_GROUP_TARGET_CMD_BUF && cb.cmd_buf != nil)
			[cb.cmd_buf popDebugGroup];
#endif
	}

	void metal_backend_t::cmd_begin_render_pass(gfx_handle_t cmd_list, const command_begin_render_pass_t& command)
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&	 cb		= _state->command_buffers.get(cmd_list);
			MTLRenderPassDescriptor* rpd	= [MTLRenderPassDescriptor renderPassDescriptor];
			NSUInteger				 width	= 0;
			NSUInteger				 height = 0;

			for (u8 i = 0; i < command.color_attachment_count; i++)
			{
				const render_pass_color_attachment_t& att  = command.color_attachments[i];
				const metal_texture_t&				  txt  = _state->textures.get(att.texture);
				const metal_texture_view_t&			  view = txt.views[att.view_index];
				BRC_ASSERT(view.type == static_cast<u8>(view_type_e::render_target));

				rpd.colorAttachments[i].texture		= txt.ptr;
				rpd.colorAttachments[i].level		= static_cast<NSUInteger>(view.base_mip_level);
				rpd.colorAttachments[i].slice		= static_cast<NSUInteger>(view.base_arr_level);
				rpd.colorAttachments[i].loadAction	= get_metal_load_action(att.load_op);
				rpd.colorAttachments[i].storeAction = get_metal_store_action(att.store_op);
				rpd.colorAttachments[i].clearColor	= MTLClearColorMake(att.clear_color.x, att.clear_color.y, att.clear_color.z, att.clear_color.w);

				if (i == 0)
				{
					width  = std::max<NSUInteger>(1u, txt.ptr.width >> view.base_mip_level);
					height = std::max<NSUInteger>(1u, txt.ptr.height >> view.base_mip_level);
				}
			}

			begin_render_pass_common(*_state, cb, rpd, width, height, false);
		}
	}

	void metal_backend_t::cmd_begin_render_pass_depth(gfx_handle_t cmd_list, const command_begin_render_pass_depth_t& command)
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&	 cb		= _state->command_buffers.get(cmd_list);
			MTLRenderPassDescriptor* rpd	= [MTLRenderPassDescriptor renderPassDescriptor];
			NSUInteger				 width	= 0;
			NSUInteger				 height = 0;

			for (u8 i = 0; i < command.color_attachment_count; i++)
			{
				const render_pass_color_attachment_t& att  = command.color_attachments[i];
				const metal_texture_t&				  txt  = _state->textures.get(att.texture);
				const metal_texture_view_t&			  view = txt.views[att.view_index];
				BRC_ASSERT(view.type == static_cast<u8>(view_type_e::render_target));

				rpd.colorAttachments[i].texture		= txt.ptr;
				rpd.colorAttachments[i].level		= static_cast<NSUInteger>(view.base_mip_level);
				rpd.colorAttachments[i].slice		= static_cast<NSUInteger>(view.base_arr_level);
				rpd.colorAttachments[i].loadAction	= get_metal_load_action(att.load_op);
				rpd.colorAttachments[i].storeAction = get_metal_store_action(att.store_op);
				rpd.colorAttachments[i].clearColor	= MTLClearColorMake(att.clear_color.x, att.clear_color.y, att.clear_color.z, att.clear_color.w);

				if (i == 0)
				{
					width  = std::max<NSUInteger>(1u, txt.ptr.width >> view.base_mip_level);
					height = std::max<NSUInteger>(1u, txt.ptr.height >> view.base_mip_level);
				}
			}

			const metal_texture_t& depth_txt = _state->textures.get(command.depth_stencil_attachment.texture);
			configure_depth_stencil_attachment(rpd, depth_txt, command.depth_stencil_attachment);

			if (width == 0)
			{
				const metal_texture_view_t& dv = depth_txt.views[command.depth_stencil_attachment.view_index];
				width						   = std::max<NSUInteger>(1u, depth_txt.ptr.width >> dv.base_mip_level);
				height						   = std::max<NSUInteger>(1u, depth_txt.ptr.height >> dv.base_mip_level);
			}

			begin_render_pass_common(*_state, cb, rpd, width, height, false);
		}
	}

	void metal_backend_t::cmd_begin_render_pass_depth_read_only(gfx_handle_t cmd_list, const command_begin_render_pass_depth_t& command)
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&	 cb		= _state->command_buffers.get(cmd_list);
			MTLRenderPassDescriptor* rpd	= [MTLRenderPassDescriptor renderPassDescriptor];
			NSUInteger				 width	= 0;
			NSUInteger				 height = 0;

			for (u8 i = 0; i < command.color_attachment_count; i++)
			{
				const render_pass_color_attachment_t& att  = command.color_attachments[i];
				const metal_texture_t&				  txt  = _state->textures.get(att.texture);
				const metal_texture_view_t&			  view = txt.views[att.view_index];
				BRC_ASSERT(view.type == static_cast<u8>(view_type_e::render_target));

				rpd.colorAttachments[i].texture		= txt.ptr;
				rpd.colorAttachments[i].level		= static_cast<NSUInteger>(view.base_mip_level);
				rpd.colorAttachments[i].slice		= static_cast<NSUInteger>(view.base_arr_level);
				rpd.colorAttachments[i].loadAction	= get_metal_load_action(att.load_op);
				rpd.colorAttachments[i].storeAction = get_metal_store_action(att.store_op);
				rpd.colorAttachments[i].clearColor	= MTLClearColorMake(att.clear_color.x, att.clear_color.y, att.clear_color.z, att.clear_color.w);

				if (i == 0)
				{
					width  = std::max<NSUInteger>(1u, txt.ptr.width >> view.base_mip_level);
					height = std::max<NSUInteger>(1u, txt.ptr.height >> view.base_mip_level);
				}
			}

			const metal_texture_t& depth_txt = _state->textures.get(command.depth_stencil_attachment.texture);
			configure_depth_stencil_attachment(rpd, depth_txt, command.depth_stencil_attachment);

			if (width == 0)
			{
				const metal_texture_view_t& dv = depth_txt.views[command.depth_stencil_attachment.view_index];
				width						   = std::max<NSUInteger>(1u, depth_txt.ptr.width >> dv.base_mip_level);
				height						   = std::max<NSUInteger>(1u, depth_txt.ptr.height >> dv.base_mip_level);
			}

			begin_render_pass_common(*_state, cb, rpd, width, height, true);
		}
	}

	void metal_backend_t::cmd_begin_render_pass_depth_only(gfx_handle_t cmd_list, const command_begin_render_pass_depth_only_t& command)
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&		cb		  = _state->command_buffers.get(cmd_list);
			MTLRenderPassDescriptor*	rpd		  = [MTLRenderPassDescriptor renderPassDescriptor];
			const metal_texture_t&		depth_txt = _state->textures.get(command.depth_stencil_attachment.texture);
			const metal_texture_view_t& dv		  = depth_txt.views[command.depth_stencil_attachment.view_index];

			configure_depth_stencil_attachment(rpd, depth_txt, command.depth_stencil_attachment);

			const NSUInteger width	= std::max<NSUInteger>(1u, depth_txt.ptr.width >> dv.base_mip_level);
			const NSUInteger height = std::max<NSUInteger>(1u, depth_txt.ptr.height >> dv.base_mip_level);

			begin_render_pass_common(*_state, cb, rpd, width, height, false);
		}
	}

	void metal_backend_t::cmd_begin_render_pass_swapchain(gfx_handle_t cmd_list, const command_begin_render_pass_swapchain_t& command)
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&	 cb		= _state->command_buffers.get(cmd_list);
			MTLRenderPassDescriptor* rpd	= [MTLRenderPassDescriptor renderPassDescriptor];
			NSUInteger				 width	= 0;
			NSUInteger				 height = 0;

			for (u8 i = 0; i < command.color_attachment_count; i++)
			{
				const render_pass_swapchain_attachment_t& att = command.color_attachments[i];
				metal_swapchain_t&						  swp = _state->swapchains.get(att.swapchain);

				if (swp.current_drawable == nil)
					swp.current_drawable = [swp.layer nextDrawable];

				if (swp.current_drawable == nil)
				{
					end_active_encoder(cb);
					cb.render_pass_skipped = true;
					return;
				}

				id<MTLTexture> tex = swp.current_drawable.texture;

				rpd.colorAttachments[i].texture		= tex;
				rpd.colorAttachments[i].level		= 0;
				rpd.colorAttachments[i].slice		= 0;
				rpd.colorAttachments[i].loadAction	= get_metal_load_action(att.load_op);
				rpd.colorAttachments[i].storeAction = get_metal_store_action(att.store_op);
				rpd.colorAttachments[i].clearColor	= MTLClearColorMake(att.clear_color.x, att.clear_color.y, att.clear_color.z, att.clear_color.w);

				if (i == 0)
				{
					width  = tex.width;
					height = tex.height;
				}
			}

			begin_render_pass_common(*_state, cb, rpd, width, height, false);
		}
	}

	void metal_backend_t::cmd_begin_render_pass_swapchain_depth(gfx_handle_t cmd_list, const command_begin_render_pass_swapchain_depth_t& command)
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&	 cb		= _state->command_buffers.get(cmd_list);
			MTLRenderPassDescriptor* rpd	= [MTLRenderPassDescriptor renderPassDescriptor];
			NSUInteger				 width	= 0;
			NSUInteger				 height = 0;

			for (u8 i = 0; i < command.color_attachment_count; i++)
			{
				const render_pass_swapchain_attachment_t& att = command.color_attachments[i];
				metal_swapchain_t&						  swp = _state->swapchains.get(att.swapchain);

				if (swp.current_drawable == nil)
					swp.current_drawable = [swp.layer nextDrawable];

				if (swp.current_drawable == nil)
				{
					end_active_encoder(cb);
					cb.render_pass_skipped = true;
					return;
				}

				id<MTLTexture> tex = swp.current_drawable.texture;

				rpd.colorAttachments[i].texture		= tex;
				rpd.colorAttachments[i].level		= 0;
				rpd.colorAttachments[i].slice		= 0;
				rpd.colorAttachments[i].loadAction	= get_metal_load_action(att.load_op);
				rpd.colorAttachments[i].storeAction = get_metal_store_action(att.store_op);
				rpd.colorAttachments[i].clearColor	= MTLClearColorMake(att.clear_color.x, att.clear_color.y, att.clear_color.z, att.clear_color.w);

				if (i == 0)
				{
					width  = tex.width;
					height = tex.height;
				}
			}

			const metal_texture_t& depth_txt = _state->textures.get(command.depth_stencil_attachment.texture);
			configure_depth_stencil_attachment(rpd, depth_txt, command.depth_stencil_attachment);

			begin_render_pass_common(*_state, cb, rpd, width, height, false);
		}
	}

	void metal_backend_t::cmd_end_render_pass(gfx_handle_t cmd_list, const command_end_render_pass_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);
		end_active_encoder(cb);
	}

	void metal_backend_t::cmd_set_scissors(gfx_handle_t cmd_list, const command_set_scissors_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);
		cb.cached_scissor		   = command;
		cb.has_scissor			   = true;

		if (cb.render_pass_skipped || cb.render_enc == nil)
			return;

		apply_render_scissor(cb.render_enc, cb.render_pass_width, cb.render_pass_height, command);
	}

	void metal_backend_t::cmd_set_viewport(gfx_handle_t cmd_list, const command_set_viewport_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);
		cb.cached_viewport		   = command;
		cb.has_viewport			   = true;

		if (cb.render_pass_skipped || cb.render_enc == nil)
			return;

		apply_render_viewport(cb.render_enc, command);
	}

	void metal_backend_t::cmd_bind_pipeline(gfx_handle_t cmd_list, const command_bind_pipeline_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);
		cb.bound_gfx_pipeline	   = command.pipeline;

		if (cb.render_pass_skipped || cb.render_enc == nil)
			return;

		const metal_shader_t& sh = _state->shaders.get(command.pipeline);
		BRC_ASSERT(!sh.is_compute && sh.render_pso != nil);

		[cb.render_enc setRenderPipelineState:sh.render_pso];
		[cb.render_enc setCullMode:sh.cull_mode];
		[cb.render_enc setFrontFacingWinding:sh.front_winding];
		[cb.render_enc setTriangleFillMode:sh.fill_mode];
		[cb.render_enc setDepthBias:sh.depth_bias slopeScale:sh.depth_bias_slope clamp:sh.depth_bias_clamp];

		if (sh.has_depth_stencil)
		{
			id<MTLDepthStencilState> ds = cb.depth_read_only ? sh.depth_stencil_ro : sh.depth_stencil;

			if (ds != nil)
				[cb.render_enc setDepthStencilState:ds];
		}
	}

	void metal_backend_t::cmd_bind_pipeline_compute(gfx_handle_t cmd_list, const command_bind_pipeline_compute_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);
		cb.bound_compute_pipeline  = command.pipeline;
		cb.compute_pipeline_dirty  = true;

		if (cb.active_encoder == metal_encoder_kind_e::compute && cb.compute_enc != nil)
		{
			const metal_shader_t& sh = _state->shaders.get(command.pipeline);
			BRC_ASSERT(sh.is_compute && sh.compute_pso != nil);
			[cb.compute_enc setComputePipelineState:sh.compute_pso];
			cb.compute_pipeline_dirty = false;
		}
	}

	void metal_backend_t::cmd_draw_instanced(gfx_handle_t cmd_list, const command_draw_instanced_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);

		if (cb.render_pass_skipped || cb.render_enc == nil || command.vertex_count_per_instance == 0 || command.instance_count == 0)
			return;

		flush_gfx_constants(*_state, cb);

		const metal_shader_t& sh = _state->shaders.get(cb.bound_gfx_pipeline);

		if (sh.needs_draw_params)
		{
			IRRuntimeDrawPrimitives(cb.render_enc, sh.primitive_type, command.start_vertex_location, command.vertex_count_per_instance, command.instance_count, command.start_instance_location);
		}
		else
		{
			[cb.render_enc drawPrimitives:sh.primitive_type
							  vertexStart:static_cast<NSUInteger>(command.start_vertex_location)
							  vertexCount:static_cast<NSUInteger>(command.vertex_count_per_instance)
							instanceCount:static_cast<NSUInteger>(command.instance_count)
							 baseInstance:static_cast<NSUInteger>(command.start_instance_location)];
		}
	}

	void metal_backend_t::cmd_draw_indexed_instanced(gfx_handle_t cmd_list, const command_draw_indexed_instanced_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);

		if (cb.render_pass_skipped || cb.render_enc == nil || command.index_count_per_instance == 0 || command.instance_count == 0)
			return;

		flush_gfx_constants(*_state, cb);

		const metal_shader_t&	sh			= _state->shaders.get(cb.bound_gfx_pipeline);
		const metal_resource_t& idx_res		= _state->resources.get(cb.index_buffer);
		const MTLIndexType		idx_type	= cb.index_size == 2 ? MTLIndexTypeUInt16 : MTLIndexTypeUInt32;
		const NSUInteger		byte_offset = static_cast<NSUInteger>(cb.index_buffer_offset) + static_cast<NSUInteger>(command.start_index_location) * static_cast<NSUInteger>(cb.index_size);

		if (sh.needs_draw_params)
		{
			IRRuntimeDrawIndexedPrimitives(cb.render_enc, sh.primitive_type, command.index_count_per_instance, idx_type, idx_res.ptr, byte_offset, command.instance_count, static_cast<int64_t>(command.base_vertex_location), command.start_instance_location);
		}
		else
		{
			[cb.render_enc drawIndexedPrimitives:sh.primitive_type
									  indexCount:static_cast<NSUInteger>(command.index_count_per_instance)
									   indexType:idx_type
									 indexBuffer:idx_res.ptr
							   indexBufferOffset:byte_offset
								   instanceCount:static_cast<NSUInteger>(command.instance_count)
									  baseVertex:static_cast<NSInteger>(command.base_vertex_location)
									baseInstance:static_cast<NSUInteger>(command.start_instance_location)];
		}
	}

	void metal_backend_t::cmd_execute_indirect(gfx_handle_t cmd_list, const command_execute_indirect_t& command) const
	{
	}

	void metal_backend_t::cmd_bind_vertex_buffers(gfx_handle_t cmd_list, const command_bind_vertex_buffers_t& command) const
	{
		BRC_ASSERT(_state != nullptr);
		BRC_ASSERT(command.slot < metal_command_buffer_t::MAX_VERTEX_SLOTS);

		metal_command_buffer_t& cb		= _state->command_buffers.get(cmd_list);
		cb.vertex_buffers[command.slot] = {
			.buffer = command.buffer,
			.offset = command.offset,
			.stride = command.vertex_size,
			.bound	= true,
		};

		if (cb.render_pass_skipped || cb.render_enc == nil)
			return;

		const metal_resource_t& res = _state->resources.get(command.buffer);
		[cb.render_enc setVertexBuffer:res.ptr offset:static_cast<NSUInteger>(command.offset) attributeStride:static_cast<NSUInteger>(command.vertex_size) atIndex:static_cast<NSUInteger>(kIRVertexBufferBindPoint + command.slot)];
	}

	void metal_backend_t::cmd_bind_index_buffers(gfx_handle_t cmd_list, const command_bind_index_buffers_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);
		cb.index_buffer			   = command.buffer;
		cb.index_buffer_offset	   = command.offset;
		cb.index_size			   = command.index_size;
	}

	void metal_backend_t::cmd_copy_resource(gfx_handle_t cmd_list, const command_copy_resource_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t& cb	 = _state->command_buffers.get(cmd_list);
			const metal_resource_t& src	 = _state->resources.get(command.source);
			const metal_resource_t& dst	 = _state->resources.get(command.destination);
			const u32				size = std::min(src.size, dst.size);

			if (size == 0)
				return;

			id<MTLBlitCommandEncoder> blit = ensure_blit_encoder(cb);
			[blit copyFromBuffer:src.ptr sourceOffset:0 toBuffer:dst.ptr destinationOffset:0 size:static_cast<NSUInteger>(size)];
		}
	}

	void metal_backend_t::cmd_copy_resource_region(gfx_handle_t cmd_list, const command_copy_resource_region_t& command) const
	{
		if (command.size == 0)
			return;

		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&	  cb   = _state->command_buffers.get(cmd_list);
			const metal_resource_t&	  src  = _state->resources.get(command.source);
			const metal_resource_t&	  dst  = _state->resources.get(command.destination);
			id<MTLBlitCommandEncoder> blit = ensure_blit_encoder(cb);

			[blit copyFromBuffer:src.ptr sourceOffset:static_cast<NSUInteger>(command.src_offset) toBuffer:dst.ptr destinationOffset:static_cast<NSUInteger>(command.dst_offset) size:static_cast<NSUInteger>(command.size)];
		}
	}

	void metal_backend_t::cmd_copy_buffer_to_texture(gfx_handle_t cmd_list, const command_copy_buffer_to_texture_t& command)
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t& cb		= _state->command_buffers.get(cmd_list);
			const metal_resource_t& staging = _state->resources.get(command.intermediate_buffer);
			const metal_texture_t&	txt		= _state->textures.get(command.destination_texture);
			u8*						dst_mem = static_cast<u8*>(staging.ptr.contents);
			BRC_ASSERT(dst_mem != nullptr);

			id<MTLBlitCommandEncoder> blit	 = ensure_blit_encoder(cb);
			u32						  offset = 0;

			for (u8 i = 0; i < command.mip_levels; i++)
			{
				offset = align_texture_size(offset);

				const texture_buffer_t& tb			  = command.textures[i];
				const u32				src_row_pitch = tb.row_pitch == 0 ? static_cast<u32>(tb.size.x) * tb.bpp : tb.row_pitch;
				const u32				dst_row_pitch = align_texture_size_pitch(src_row_pitch);
				const u32				row_count	  = format_get_row_count(txt.brc_format, tb.size.y);
				const u32				slice_bytes	  = dst_row_pitch * row_count;
				BRC_ASSERT(offset + slice_bytes <= staging.size);

				if (src_row_pitch == dst_row_pitch)
				{
					BRC_MEMCPY(dst_mem + offset, tb.pixels, static_cast<size_t>(slice_bytes));
				}
				else
				{
					for (u32 row = 0; row < row_count; row++)
						BRC_MEMCPY(dst_mem + offset + row * dst_row_pitch, tb.pixels + row * src_row_pitch, static_cast<size_t>(src_row_pitch));
				}

				[blit copyFromBuffer:staging.ptr
						   sourceOffset:static_cast<NSUInteger>(offset)
					  sourceBytesPerRow:static_cast<NSUInteger>(dst_row_pitch)
					sourceBytesPerImage:static_cast<NSUInteger>(slice_bytes)
							 sourceSize:MTLSizeMake(static_cast<NSUInteger>(tb.size.x), static_cast<NSUInteger>(tb.size.y), 1u)
							  toTexture:txt.ptr
					   destinationSlice:static_cast<NSUInteger>(command.destination_slice)
					   destinationLevel:static_cast<NSUInteger>(i)
					  destinationOrigin:MTLOriginMake(0, 0, 0)];

				offset += slice_bytes;
			}
		}
	}

	void metal_backend_t::cmd_copy_buffer_region_to_texture(gfx_handle_t cmd_list, const command_copy_buffer_region_to_texture_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&	  cb			  = _state->command_buffers.get(cmd_list);
			const metal_resource_t&	  res			  = _state->resources.get(command.src_buffer);
			const metal_texture_t&	  txt			  = _state->textures.get(command.dst_texture);
			const u32				  row_count		  = format_get_row_count(txt.brc_format, command.height);
			const u32				  bytes_per_image = command.src_row_pitch * row_count;
			id<MTLBlitCommandEncoder> blit			  = ensure_blit_encoder(cb);

			[blit copyFromBuffer:res.ptr
					   sourceOffset:static_cast<NSUInteger>(command.src_offset)
				  sourceBytesPerRow:static_cast<NSUInteger>(command.src_row_pitch)
				sourceBytesPerImage:static_cast<NSUInteger>(bytes_per_image)
						 sourceSize:MTLSizeMake(static_cast<NSUInteger>(command.width), static_cast<NSUInteger>(command.height), 1u)
						  toTexture:txt.ptr
				   destinationSlice:0
				   destinationLevel:static_cast<NSUInteger>(command.dst_mip)
				  destinationOrigin:MTLOriginMake(static_cast<NSUInteger>(command.dst_x), static_cast<NSUInteger>(command.dst_y), 0)];
		}
	}

	void metal_backend_t::cmd_copy_texture_to_buffer(gfx_handle_t cmd_list, const command_copy_texture_to_buffer_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&	  cb			  = _state->command_buffers.get(cmd_list);
			const metal_texture_t&	  txt			  = _state->textures.get(command.src_texture);
			const metal_resource_t&	  res			  = _state->resources.get(command.dest_buffer);
			const u32				  row_pitch		  = align_texture_size_pitch(command.size.x * command.bpp);
			const u32				  bytes_per_image = row_pitch * command.size.y;
			const MTLBlitOption		  blit_options	  = txt.metal_format == MTLPixelFormatDepth32Float_Stencil8 ? MTLBlitOptionDepthFromDepthStencil : MTLBlitOptionNone;
			id<MTLBlitCommandEncoder> blit			  = ensure_blit_encoder(cb);

			[blit copyFromTexture:txt.ptr
							 sourceSlice:static_cast<NSUInteger>(command.src_layer)
							 sourceLevel:static_cast<NSUInteger>(command.src_mip)
							sourceOrigin:MTLOriginMake(0, 0, 0)
							  sourceSize:MTLSizeMake(static_cast<NSUInteger>(command.size.x), static_cast<NSUInteger>(command.size.y), 1u)
								toBuffer:res.ptr
					   destinationOffset:0
				  destinationBytesPerRow:static_cast<NSUInteger>(row_pitch)
				destinationBytesPerImage:static_cast<NSUInteger>(bytes_per_image)
								 options:blit_options];
		}
	}

	void metal_backend_t::cmd_copy_texture_to_texture(gfx_handle_t cmd_list, const command_copy_texture_to_texture_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t&	  cb	= _state->command_buffers.get(cmd_list);
			const metal_texture_t&	  src	= _state->textures.get(command.source);
			const metal_texture_t&	  dst	= _state->textures.get(command.destination);
			const NSUInteger		  mip_w = std::max<NSUInteger>(1u, src.ptr.width >> command.source_mip);
			const NSUInteger		  mip_h = std::max<NSUInteger>(1u, src.ptr.height >> command.source_mip);
			const NSUInteger		  mip_d = std::max<NSUInteger>(1u, src.ptr.depth >> command.source_mip);
			id<MTLBlitCommandEncoder> blit	= ensure_blit_encoder(cb);

			[blit copyFromTexture:src.ptr
					  sourceSlice:static_cast<NSUInteger>(command.source_layer)
					  sourceLevel:static_cast<NSUInteger>(command.source_mip)
					 sourceOrigin:MTLOriginMake(0, 0, 0)
					   sourceSize:MTLSizeMake(mip_w, mip_h, mip_d)
						toTexture:dst.ptr
				 destinationSlice:static_cast<NSUInteger>(command.destination_layer)
				 destinationLevel:static_cast<NSUInteger>(command.destination_mip)
				destinationOrigin:MTLOriginMake(0, 0, 0)];
		}
	}

	void metal_backend_t::cmd_bind_constants(gfx_handle_t cmd_list, const command_bind_constants_t& command) const
	{
		if (command.count == 0)
			return;

		BRC_ASSERT(_state != nullptr);
		BRC_ASSERT(command.param_index == 0);
		BRC_ASSERT(command.offset + command.count <= constant_max);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);
		BRC_MEMCPY(cb.gfx_root_constants + command.offset, command.data, static_cast<size_t>(command.count) * sizeof(u32));
		cb.gfx_constants_dirty = true;
	}

	void metal_backend_t::cmd_bind_constants_compute(gfx_handle_t cmd_list, const command_bind_constants_t& command) const
	{
		if (command.count == 0)
			return;

		BRC_ASSERT(_state != nullptr);
		BRC_ASSERT(command.param_index == 0);
		BRC_ASSERT(command.offset + command.count <= constant_max);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);
		BRC_MEMCPY(cb.compute_root_constants + command.offset, command.data, static_cast<size_t>(command.count) * sizeof(u32));
		cb.compute_constants_dirty = true;
	}

	void metal_backend_t::cmd_bind_layout(gfx_handle_t cmd_list, const command_bind_layout_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);

		if (cb.bound_gfx_layout != command.layout)
		{
			cb.bound_gfx_layout	   = command.layout;
			cb.gfx_constants_dirty = true;
		}
	}

	void metal_backend_t::cmd_bind_layout_compute(gfx_handle_t cmd_list, const command_bind_layout_compute_t& command) const
	{
		BRC_ASSERT(_state != nullptr);

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);

		if (cb.bound_compute_layout != command.layout)
		{
			cb.bound_compute_layout	   = command.layout;
			cb.compute_constants_dirty = true;
		}
	}

	void metal_backend_t::cmd_dispatch(gfx_handle_t cmd_list, const command_dispatch_t& command) const
	{
		if (command.group_size_x == 0 || command.group_size_y == 0 || command.group_size_z == 0)
			return;

		BRC_ASSERT(_state != nullptr);

		@autoreleasepool
		{
			metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);
			const metal_shader_t&	sh = _state->shaders.get(cb.bound_compute_pipeline);
			BRC_ASSERT(sh.is_compute && sh.compute_pso != nil);

			id<MTLComputeCommandEncoder> enc = ensure_compute_encoder(*_state, cb);

			if (cb.compute_pipeline_dirty)
			{
				[enc setComputePipelineState:sh.compute_pso];
				cb.compute_pipeline_dirty = false;
			}

			if (cb.compute_constants_dirty)
			{
				metal_top_level_ab_t ab = {};
				BRC_MEMCPY(ab.constants, cb.compute_root_constants, sizeof(ab.constants));

				if (!cb.bound_compute_layout.is_null())
					ab.static_sampler_table_va = _state->bind_layouts.get(cb.bound_compute_layout).static_sampler_table_gpu_va;

				[enc setBytes:&ab length:sizeof(ab) atIndex:kIRArgumentBufferBindPoint];
				cb.compute_constants_dirty = false;
			}

			[enc dispatchThreadgroups:MTLSizeMake(command.group_size_x, command.group_size_y, command.group_size_z) threadsPerThreadgroup:MTLSizeMake(sh.tg_size[0], sh.tg_size[1], sh.tg_size[2])];
		}
	}

	void metal_backend_t::cmd_barrier(gfx_handle_t cmd_list, const command_barrier_t& command)
	{
		BRC_ASSERT(_state != nullptr);

		bool needs_memory_barrier = false;

		for (u16 i = 0; i < command.barrier_count; i++)
		{
			const barrier_t& bar = command.barriers[i];

			if (bar.flags.is_set(barrier_flags_e::baf_is_uav))
			{
				needs_memory_barrier = true;
			}
			else
			{
				if (bar.flags.is_set(barrier_flags_e::baf_is_texture) && bar.mip_count == 0)
					set_texture_state(bar.texture, bar.to_states);

				needs_memory_barrier = true;
			}
		}

		if (!needs_memory_barrier)
			return;

		metal_command_buffer_t& cb = _state->command_buffers.get(cmd_list);

		if (cb.active_encoder == metal_encoder_kind_e::compute && cb.compute_enc != nil)
			[cb.compute_enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
		else if (cb.active_encoder == metal_encoder_kind_e::render && cb.render_enc != nil)
			[cb.render_enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures | MTLBarrierScopeRenderTargets afterStages:MTLRenderStageFragment beforeStages:MTLRenderStageVertex | MTLRenderStageFragment];
	}
}
