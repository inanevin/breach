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
#include "core/gfx/backend/metal/metal_shader_blob.hpp"
#include "core/gfx/common/gfx_constants.hpp"
#include "core/gfx/common/shader_description.hpp"
#include "core/gfx/util/gfx_util.hpp"
#include "core/data/string_util.hpp"
#include "core/io/log.hpp"
#include "core/memory/memory.hpp"

#include <cstring>
#include <dxc/WinAdapter.h>
#include <dxc/dxcapi.h>
#include <metal_irconverter/metal_irconverter.h>

namespace brc
{
	namespace
	{
		IRFilter to_ir_filter(const sampler_desc_t& desc)
		{
			const bool compare = desc.use_compare;

			if (desc.min_filter == sampler_filter_e::anisotropic || desc.mag_filter == sampler_filter_e::anisotropic)
				return compare ? IRFilterComparisonAnisotropic : IRFilterAnisotropic;
			if (desc.mip_filter == sampler_filter_e::linear && desc.min_filter == sampler_filter_e::linear && desc.mag_filter == sampler_filter_e::linear)
				return compare ? IRFilterComparisonMinMagMipLinear : IRFilterMinMagMipLinear;
			if (desc.mip_filter == sampler_filter_e::nearest && desc.min_filter == sampler_filter_e::linear && desc.mag_filter == sampler_filter_e::linear)
				return compare ? IRFilterComparisonMinMagLinearMipPoint : IRFilterMinMagLinearMipPoint;
			if (desc.mip_filter == sampler_filter_e::linear && desc.min_filter == sampler_filter_e::linear && desc.mag_filter == sampler_filter_e::nearest)
				return compare ? IRFilterComparisonMinLinearMagPointMipLinear : IRFilterMinLinearMagPointMipLinear;
			if (desc.mip_filter == sampler_filter_e::nearest && desc.min_filter == sampler_filter_e::linear && desc.mag_filter == sampler_filter_e::nearest)
				return compare ? IRFilterComparisonMinLinearMagMipPoint : IRFilterMinLinearMagMipPoint;
			if (desc.mip_filter == sampler_filter_e::linear && desc.min_filter == sampler_filter_e::nearest && desc.mag_filter == sampler_filter_e::linear)
				return compare ? IRFilterComparisonMinPointMagMipLinear : IRFilterMinPointMagMipLinear;
			if (desc.mip_filter == sampler_filter_e::nearest && desc.min_filter == sampler_filter_e::nearest && desc.mag_filter == sampler_filter_e::linear)
				return compare ? IRFilterComparisonMinPointMagLinearMipPoint : IRFilterMinPointMagLinearMipPoint;
			if (desc.mip_filter == sampler_filter_e::linear && desc.min_filter == sampler_filter_e::nearest && desc.mag_filter == sampler_filter_e::nearest)
				return compare ? IRFilterComparisonMinMagPointMipLinear : IRFilterMinMagPointMipLinear;
			if (desc.mip_filter == sampler_filter_e::nearest && desc.min_filter == sampler_filter_e::nearest && desc.mag_filter == sampler_filter_e::nearest)
				return compare ? IRFilterComparisonMinMagMipPoint : IRFilterMinMagMipPoint;

			return compare ? IRFilterComparisonMinMagMipLinear : IRFilterMinMagMipLinear;
		}

		IRTextureAddressMode to_ir_address_mode(address_mode_e mode)
		{
			switch (mode)
			{
			case address_mode_e::repeat:
				return IRTextureAddressModeWrap;
			case address_mode_e::border:
				return IRTextureAddressModeBorder;
			case address_mode_e::clamp:
				return IRTextureAddressModeClamp;
			case address_mode_e::mirrored_repeat:
				return IRTextureAddressModeMirror;
			case address_mode_e::mirrored_clamp:
				return IRTextureAddressModeMirrorOnce;
			default:
				return IRTextureAddressModeClamp;
			}
		}

		IRComparisonFunction to_ir_compare_func(const sampler_desc_t& desc)
		{
			if (!desc.use_compare)
				return IRComparisonFunctionNever;

			switch (desc.compare)
			{
			case compare_op_e::never:
				return IRComparisonFunctionNever;
			case compare_op_e::less:
				return IRComparisonFunctionLess;
			case compare_op_e::equal:
				return IRComparisonFunctionEqual;
			case compare_op_e::lequal:
				return IRComparisonFunctionLessEqual;
			case compare_op_e::greater:
				return IRComparisonFunctionGreater;
			case compare_op_e::nequal:
				return IRComparisonFunctionNotEqual;
			case compare_op_e::gequal:
				return IRComparisonFunctionGreaterEqual;
			case compare_op_e::always:
				return IRComparisonFunctionAlways;
			default:
				return IRComparisonFunctionNever;
			}
		}

		IRStaticBorderColor to_ir_border_color(sampler_border_e border)
		{
			if (border == sampler_border_e::white)
				return IRStaticBorderColorOpaqueWhite;

			return IRStaticBorderColorTransparentBlack;
		}

		IRShaderVisibility to_ir_visibility(shader_stage_e stage)
		{
			switch (stage)
			{
			case shader_stage_e::vertex:
				return IRShaderVisibilityVertex;
			case shader_stage_e::fragment:
				return IRShaderVisibilityPixel;
			case shader_stage_e::compute:
			case shader_stage_e::all:
			default:
				return IRShaderVisibilityAll;
			}
		}

		IRRootSignature* create_global_root_signature(bool is_compute)
		{
			IRRootParameter1 root_param			= {};
			root_param.ParameterType			= IRRootParameterType32BitConstants;
			root_param.Constants.ShaderRegister = 0;
			root_param.Constants.RegisterSpace	= 0;
			root_param.Constants.Num32BitValues = constant_max;
			root_param.ShaderVisibility			= IRShaderVisibilityAll;

			global_static_sampler_binding_t sampler_bindings[gfx_util_t::GLOBAL_STATIC_SAMPLER_MAX] = {};
			const u8						sampler_count											= gfx_util_t::get_global_static_samplers(is_compute, sampler_bindings);

			IRStaticSamplerDescriptor static_samplers[gfx_util_t::GLOBAL_STATIC_SAMPLER_MAX] = {};

			for (u8 i = 0; i < sampler_count; ++i)
			{
				const global_static_sampler_binding_t& entry = sampler_bindings[i];
				static_samplers[i]							 = {
					.Filter			  = to_ir_filter(entry.desc),
					.AddressU		  = to_ir_address_mode(entry.desc.address_u),
					.AddressV		  = to_ir_address_mode(entry.desc.address_v),
					.AddressW		  = to_ir_address_mode(entry.desc.address_w),
					.MipLODBias		  = entry.desc.lod_bias,
					.MaxAnisotropy	  = entry.desc.anisotropy,
					.ComparisonFunc	  = to_ir_compare_func(entry.desc),
					.BorderColor	  = to_ir_border_color(entry.desc.border),
					.MinLOD			  = entry.desc.min_lod,
					.MaxLOD			  = entry.desc.max_lod,
					.ShaderRegister	  = entry.binding,
					.RegisterSpace	  = entry.set,
					.ShaderVisibility = to_ir_visibility(entry.visibility),
				};
			}

			u32 flags = static_cast<u32>(IRRootSignatureFlagCBVSRVUAVHeapDirectlyIndexed) | static_cast<u32>(IRRootSignatureFlagSamplerHeapDirectlyIndexed);

			if (!is_compute)
				flags |= static_cast<u32>(IRRootSignatureFlagAllowInputAssemblerInputLayout);

			IRVersionedRootSignatureDescriptor desc = {};
			desc.version							= IRRootSignatureVersion_1_1;
			desc.desc_1_1.NumParameters				= 1;
			desc.desc_1_1.pParameters				= &root_param;
			desc.desc_1_1.NumStaticSamplers			= sampler_count;
			desc.desc_1_1.pStaticSamplers			= static_samplers;
			desc.desc_1_1.Flags						= static_cast<IRRootSignatureFlags>(flags);

			IRError*		 error	  = nullptr;
			IRRootSignature* root_sig = IRRootSignatureCreateFromDescriptor(&desc, &error);

			if (root_sig == nullptr)
			{
				const u32 code = error != nullptr ? IRErrorGetCode(error) : 0u;
				BRC_ERR("failed to create Metal IR root signature (error code {0})", code);

				if (error != nullptr)
					IRErrorDestroy(error);

				return nullptr;
			}

			return root_sig;
		}

		bool compile_hlsl_to_dxil(const wchar_t* target_profile, const char* entry, const string_t& source, const vector_t<string_t>& defines, const vector_t<string_t>& source_paths, vector_t<u8>& out_dxil)
		{
			out_dxil.resize(0);

			CComPtr<IDxcCompiler3> compiler = nullptr;

			if (FAILED(DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler))) || compiler == nullptr)
			{
				BRC_ERR("failed to create IDxcCompiler3 instance");
				return false;
			}

			CComPtr<IDxcUtils> utils = nullptr;

			if (FAILED(DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(&utils))) || utils == nullptr)
			{
				BRC_ERR("failed to create IDxcUtils instance");
				return false;
			}

			CComPtr<IDxcBlobEncoding> source_blob = nullptr;

			if (FAILED(utils->CreateBlobFromPinned(source.c_str(), static_cast<UINT32>(source.size()), CP_UTF8, &source_blob)) || source_blob == nullptr)
			{
				BRC_ERR("failed to wrap HLSL source in DXC blob");
				return false;
			}

			DxcBuffer source_buffer{
				.Ptr	  = source_blob->GetBufferPointer(),
				.Size	  = source_blob->GetBufferSize(),
				.Encoding = CP_UTF8,
			};

			const wstring_t		entry_wide	= string_util::to_wstr(entry);
			vector_t<wstring_t> arg_storage = {};
			arg_storage.reserve(defines.size() + source_paths.size());

			vector_t<LPCWSTR> arguments = {
				L"-T",
				target_profile,
				L"-E",
				entry_wide.c_str(),
				DXC_ARG_WARNINGS_ARE_ERRORS,
				L"-HV",
				L"2021",
#ifdef BRC_DEBUG
				DXC_ARG_PREFER_FLOW_CONTROL,
				DXC_ARG_SKIP_OPTIMIZATIONS,
#else
				L"-Qstrip_debug",
				L"-Qstrip_reflect",
				DXC_ARG_OPTIMIZATION_LEVEL3,
#endif
			};

			for (const string_t& def : defines)
			{
				arg_storage.push_back(L"-D" + string_util::to_wstr(def));
				arguments.push_back(arg_storage.back().c_str());
			}

			for (const string_t& src_path : source_paths)
			{
				arg_storage.push_back(string_util::to_wstr(src_path));
				arguments.push_back(L"-I");
				arguments.push_back(arg_storage.back().c_str());
			}

			CComPtr<IDxcIncludeHandler> include_handler = nullptr;

			if (FAILED(utils->CreateDefaultIncludeHandler(&include_handler)) || include_handler == nullptr)
			{
				BRC_ERR("failed to create DXC include handler");
				return false;
			}

			CComPtr<IDxcResult> result = nullptr;

			if (FAILED(compiler->Compile(&source_buffer, arguments.data(), static_cast<UINT32>(arguments.size()), include_handler, IID_PPV_ARGS(&result))) || result == nullptr)
			{
				BRC_ERR("DXC Compile call failed for entry {0}", entry);
				return false;
			}

			CComPtr<IDxcBlobUtf8> errors = nullptr;
			result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr);

			if (errors != nullptr && errors->GetStringLength() > 0)
			{
				BRC_ERR("DXC error ({0}): {1}", entry, errors->GetStringPointer());
				return false;
			}

			HRESULT status = S_OK;
			result->GetStatus(&status);

			if (FAILED(status))
			{
				BRC_ERR("DXC compilation failed for entry {0} (hr={1})", entry, static_cast<u32>(status));
				return false;
			}

			CComPtr<IDxcBlob> dxil_blob = nullptr;

			if (FAILED(result->GetResult(&dxil_blob)) || dxil_blob == nullptr || dxil_blob->GetBufferSize() == 0)
			{
				BRC_ERR("DXC produced an empty DXIL blob for entry {0}", entry);
				return false;
			}

			out_dxil.resize(dxil_blob->GetBufferSize());
			BRC_MEMCPY(out_dxil.data(), dxil_blob->GetBufferPointer(), out_dxil.size());
			return true;
		}

		bool convert_dxil_to_metal_blob(const vector_t<u8>& dxil, IRShaderStage ir_stage, const char* entry, bool is_compute, span_t<u8>& out)
		{
			out = {};

			IRRootSignature* root_sig = create_global_root_signature(is_compute);

			if (root_sig == nullptr)
				return false;

			IRCompiler* compiler = IRCompilerCreate();

			if (compiler == nullptr)
			{
				IRRootSignatureDestroy(root_sig);
				BRC_ERR("failed to create Metal IRCompiler");
				return false;
			}

			IRCompilerSetGlobalRootSignature(compiler, root_sig);
			IRCompilerSetEntryPointName(compiler, entry);
			IRCompilerSetMinimumGPUFamily(compiler, IRGPUFamilyApple7);
			IRCompilerSetMinimumDeploymentTarget(compiler, IROperatingSystem_macOS, "15.0.0");
			IRCompilerSetValidationFlags(compiler, IRCompilerValidationFlagNone);

			if (ir_stage == IRShaderStageVertex)
			{
				IRCompilerSetStageInGenerationMode(compiler, IRStageInCodeGenerationModeUseMetalVertexFetch);
				IRCompilerSetInputTopology(compiler, IRInputTopologyTriangle);
				IRCompilerSetCompatibilityFlags(compiler, IRCompatibilityFlagPositionInvariance);
			}

			IRObject* dxil_obj = IRObjectCreateFromDXIL(dxil.data(), dxil.size(), IRBytecodeOwnershipNone);

			if (dxil_obj == nullptr)
			{
				IRCompilerDestroy(compiler);
				IRRootSignatureDestroy(root_sig);
				BRC_ERR("IRObjectCreateFromDXIL failed for entry {0}", entry);
				return false;
			}

			IRError*  error	   = nullptr;
			IRObject* metal_ir = IRCompilerAllocCompileAndLink(compiler, entry, dxil_obj, &error);

			IRObjectDestroy(dxil_obj);
			IRCompilerDestroy(compiler);
			IRRootSignatureDestroy(root_sig);

			if (metal_ir == nullptr)
			{
				const u32	code	= error != nullptr ? IRErrorGetCode(error) : 0u;
				const char* payload = error != nullptr ? static_cast<const char*>(IRErrorGetPayload(error)) : nullptr;
				BRC_ERR("Metal Shader Converter failed for entry {0} (code {1}): {2}", entry, code, payload != nullptr ? payload : "");

				if (error != nullptr)
					IRErrorDestroy(error);

				return false;
			}

			IRMetalLibBinary* metallib = IRMetalLibBinaryCreate();

			if (!IRObjectGetMetalLibBinary(metal_ir, ir_stage, metallib))
			{
				IRMetalLibBinaryDestroy(metallib);
				IRObjectDestroy(metal_ir);
				BRC_ERR("IRObjectGetMetalLibBinary failed for entry {0}", entry);
				return false;
			}

			IRShaderReflection* reflection = IRShaderReflectionCreate();
			const bool			has_refl   = IRObjectGetReflection(metal_ir, ir_stage, reflection);

			const char* resolved_entry = (has_refl && IRShaderReflectionGetEntryPointFunctionName(reflection) != nullptr) ? IRShaderReflectionGetEntryPointFunctionName(reflection) : entry;

			metal_shader_blob_header_t			  header		= {};
			vector_t<metal_shader_vertex_input_t> vertex_inputs = {};

			if (has_refl && ir_stage == IRShaderStageCompute)
			{
				IRVersionedCSInfo cs_info = {};

				if (IRShaderReflectionCopyComputeInfo(reflection, IRReflectionVersion_1_0, &cs_info))
				{
					header.tg_size[0] = cs_info.info_1_0.tg_size[0];
					header.tg_size[1] = cs_info.info_1_0.tg_size[1];
					header.tg_size[2] = cs_info.info_1_0.tg_size[2];
					IRShaderReflectionReleaseComputeInfo(&cs_info);
				}
			}
			else if (has_refl && ir_stage == IRShaderStageVertex)
			{
				IRVersionedVSInfo vs_info = {};

				if (IRShaderReflectionCopyVertexInfo(reflection, IRReflectionVersion_1_0, &vs_info))
				{
					if (vs_info.info_1_0.needs_draw_params)
						header.flags |= METAL_SHADER_BLOB_FLAG_DRAW_PARAM;

					vertex_inputs.reserve(vs_info.info_1_0.num_vertex_inputs);

					for (size_t i = 0; i < vs_info.info_1_0.num_vertex_inputs; ++i)
					{
						metal_shader_vertex_input_t input = {};
						input.attribute_index			  = vs_info.info_1_0.vertex_inputs[i].attributeIndex;

						if (vs_info.info_1_0.vertex_inputs[i].name != nullptr)
						{
							const size_t name_len = std::min<size_t>(std::strlen(vs_info.info_1_0.vertex_inputs[i].name), sizeof(input.semantic) - 1u);
							BRC_MEMCPY(input.semantic, vs_info.info_1_0.vertex_inputs[i].name, name_len);
							input.semantic[name_len] = '\0';
						}

						vertex_inputs.push_back(input);
					}

					IRShaderReflectionReleaseVertexInfo(&vs_info);
				}
			}

			const size_t metallib_size = IRMetalLibGetBytecodeSize(metallib);
			const size_t entry_len	   = std::strlen(resolved_entry);
			const size_t entry_bytes   = entry_len + 1u;
			const size_t input_bytes   = vertex_inputs.size() * sizeof(metal_shader_vertex_input_t);
			const size_t total_size	   = sizeof(metal_shader_blob_header_t) + entry_bytes + input_bytes + metallib_size;

			header.entry_name_len	  = static_cast<u32>(entry_len);
			header.vertex_input_count = static_cast<u32>(vertex_inputs.size());
			header.metallib_size	  = static_cast<u32>(metallib_size);

			out.data = new u8[total_size];
			out.size = total_size;

			u8* cursor = out.data;
			BRC_MEMCPY(cursor, &header, sizeof(header));
			cursor += sizeof(header);

			BRC_MEMCPY(cursor, resolved_entry, entry_bytes);
			cursor += entry_bytes;

			if (input_bytes > 0)
			{
				BRC_MEMCPY(cursor, vertex_inputs.data(), input_bytes);
				cursor += input_bytes;
			}

			IRMetalLibGetBytecode(metallib, cursor);

			IRShaderReflectionDestroy(reflection);
			IRMetalLibBinaryDestroy(metallib);
			IRObjectDestroy(metal_ir);
			return true;
		}
	}

	bool metal_backend_t::compile_shader_vertex_pixel(u8 stage, const string_t& source, const vector_t<string_t>& defines, const vector_t<string_t>& source_paths, const char* entry, span_t<u8>& out, bool compile_layout, span_t<u8>& out_layout)
	{
		out_layout = {};

		const bool			is_vertex	   = stage == static_cast<u8>(shader_stage_e::vertex);
		const wchar_t*		target_profile = is_vertex ? L"vs_6_6" : L"ps_6_6";
		const IRShaderStage ir_stage	   = is_vertex ? IRShaderStageVertex : IRShaderStageFragment;

		vector_t<u8> dxil = {};

		if (!compile_hlsl_to_dxil(target_profile, entry, source, defines, source_paths, dxil))
			return false;

		return convert_dxil_to_metal_blob(dxil, ir_stage, entry, false, out);
	}

	bool metal_backend_t::compile_shader_compute(const string_t& source, const vector_t<string_t>& source_paths, const char* entry, span_t<u8>& out, bool compile_layout, span_t<u8>& out_layout)
	{
		out_layout = {};

		const vector_t<string_t> defines = {};
		vector_t<u8>			 dxil	 = {};

		if (!compile_hlsl_to_dxil(L"cs_6_6", entry, source, defines, source_paths, dxil))
			return false;

		return convert_dxil_to_metal_blob(dxil, IRShaderStageCompute, entry, true, out);
	}
}
