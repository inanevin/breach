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

#include "dx12_backend.hpp"
#include "core/data/string_util.hpp"
#include "core/gfx/common/shader_description.hpp"
#include "core/io/log.hpp"
#include "core/memory/memory.hpp"
#ifdef BRC_PROFILE
#include <fstream>
#endif
#include <objidl.h>
#include <wrl/client.h>
#include <dxcapi/dxcapi.h>

namespace brc
{
	namespace
	{
		using Microsoft::WRL::ComPtr;

		bool compile_dxil(const wchar_t* profile, const string_t& source, const vector_t<string_t>& defines, const vector_t<string_t>& source_paths, const char* entry, span_t<u8>& out, bool compile_layout, span_t<u8>& out_layout)
		{
			out		   = {};
			out_layout = {};

			ComPtr<IDxcCompiler3> compiler		  = {};
			const HRESULT		  compiler_result = DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler));

			if (FAILED(compiler_result))
			{
				BRC_ERR("failed to create DXC compiler for {0} (hr={1})", entry, static_cast<u32>(compiler_result));
				return false;
			}

			ComPtr<IDxcUtils> utils		   = {};
			const HRESULT	  utils_result = DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(&utils));

			if (FAILED(utils_result))
			{
				BRC_ERR("failed to create DXC utilities for {0} (hr={1})", entry, static_cast<u32>(utils_result));
				return false;
			}

			ComPtr<IDxcIncludeHandler> include_handler = {};
			const HRESULT			   include_result  = utils->CreateDefaultIncludeHandler(&include_handler);

			if (FAILED(include_result))
			{
				BRC_ERR("failed to create DXC include handler for {0} (hr={1})", entry, static_cast<u32>(include_result));
				return false;
			}

			const DxcBuffer source_buffer{
				.Ptr	  = source.c_str(),
				.Size	  = source.size(),
				.Encoding = DXC_CP_UTF8,
			};

			const wstring_t		entry_wide	= string_util::to_wstr(entry);
			vector_t<wstring_t> arg_storage = {};
			arg_storage.reserve(defines.size() + source_paths.size());

			vector_t<LPCWSTR> arguments = {
				L"-T",
				profile,
				L"-E",
				entry_wide.c_str(),
				DXC_ARG_WARNINGS_ARE_ERRORS,
				L"-HV",
				L"2021",
#ifdef BRC_PROFILE
				DXC_ARG_DEBUG,
#endif
#ifdef BRC_DEBUG
				DXC_ARG_PREFER_FLOW_CONTROL,
				DXC_ARG_SKIP_OPTIMIZATIONS,
#else
				L"-Qstrip_debug",
				L"-Qstrip_reflect",
				DXC_ARG_OPTIMIZATION_LEVEL3,
#endif
			};

			for (const string_t& define : defines)
			{
				arg_storage.push_back(L"-D" + string_util::to_wstr(define));
				arguments.push_back(arg_storage.back().c_str());
			}

			for (const string_t& path : source_paths)
			{
				arg_storage.push_back(string_util::to_wstr(path));
				arguments.push_back(L"-I");
				arguments.push_back(arg_storage.back().c_str());
			}

			ComPtr<IDxcResult> result		  = {};
			const HRESULT	   compile_result = compiler->Compile(&source_buffer, arguments.data(), static_cast<u32>(arguments.size()), include_handler.Get(), IID_PPV_ARGS(&result));

			if (FAILED(compile_result))
			{
				BRC_ERR("DXC failed to compile {0} (hr={1})", entry, static_cast<u32>(compile_result));
				return false;
			}

			ComPtr<IDxcBlobUtf8> errors = {};
			result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr);

			if (errors && errors->GetStringLength() > 0)
			{
				BRC_ERR("DXC error in {0}: {1}", entry, errors->GetStringPointer());
				return false;
			}

			HRESULT		  status		= S_OK;
			const HRESULT status_result = result->GetStatus(&status);

			if (FAILED(status_result) || FAILED(status))
			{
				BRC_ERR("DXC compilation failed for {0} (hr={1})", entry, static_cast<u32>(FAILED(status_result) ? status_result : status));
				return false;
			}

			ComPtr<IDxcBlob> code		 = {};
			const HRESULT	 code_result = result->GetResult(&code);

			if (FAILED(code_result) || !code || code->GetBufferSize() == 0)
			{
				BRC_ERR("DXC produced no bytecode for {0} (hr={1})", entry, static_cast<u32>(code_result));
				return false;
			}

#ifdef BRC_PROFILE
			ComPtr<IDxcBlob>	 debug_data = {};
			ComPtr<IDxcBlobWide> debug_path = {};
			result->GetOutput(DXC_OUT_PDB, IID_PPV_ARGS(&debug_data), &debug_path);

			if (debug_data && debug_path)
			{
				const string_t path = string_util::wchar_to_char(debug_path->GetStringPointer());
				std::ofstream  file(path, std::ios::binary);
				file.write(static_cast<const char*>(debug_data->GetBufferPointer()), debug_data->GetBufferSize());
				file.close();

				if (!file)
					BRC_WARN("failed to write shader PDB {0}", path);
			}
#endif

			if (compile_layout && result->HasOutput(DXC_OUT_ROOT_SIGNATURE))
			{
				ComPtr<IDxcBlob> root_signature = {};
				const HRESULT	 layout_result	= result->GetOutput(DXC_OUT_ROOT_SIGNATURE, IID_PPV_ARGS(&root_signature), nullptr);

				if (FAILED(layout_result) || !root_signature)
				{
					BRC_ERR("failed to extract root signature for {0} (hr={1})", entry, static_cast<u32>(layout_result));
					return false;
				}

				out_layout.size = root_signature->GetBufferSize();
				out_layout.data = new u8[out_layout.size];
				BRC_MEMCPY(out_layout.data, root_signature->GetBufferPointer(), out_layout.size);
			}

			out.size = code->GetBufferSize();
			out.data = new u8[out.size];
			BRC_MEMCPY(out.data, code->GetBufferPointer(), out.size);
			return true;
		}
	}

	bool dx12_backend_t::compile_shader_vertex_pixel(u8 stage, const string_t& source, const vector_t<string_t>& defines, const vector_t<string_t>& source_paths, const char* entry_t, span_t<u8>& out, bool compile_layout, span_t<u8>& out_layout)
	{
		const wchar_t* profile = stage == shader_stage_e::vertex ? L"vs_6_6" : L"ps_6_6";
		return compile_dxil(profile, source, defines, source_paths, entry_t, out, compile_layout, out_layout);
	}

	bool dx12_backend_t::compile_shader_compute(const string_t& source, const vector_t<string_t>& source_paths, const char* entry_t, span_t<u8>& out, bool compile_layout, span_t<u8>& out_layout)
	{
		return compile_dxil(L"cs_6_6", source, {}, source_paths, entry_t, out, compile_layout, out_layout);
	}
}
