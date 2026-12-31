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

#include "core/common/size_definitions.hpp"
#include "core/data/span.hpp"

namespace brc
{
	static constexpr u32 METAL_SHADER_BLOB_MAGIC		   = 0x4D534844u;
	static constexpr u32 METAL_SHADER_BLOB_VERSION		   = 2u;
	static constexpr u32 METAL_SHADER_BLOB_FLAG_DRAW_PARAM = 1u << 0;

	/// <summary>[Engine Internal] Reflection entry mapping an HLSL vertex input semantic name to its Metal vertex attribute index.</summary>
	struct metal_shader_vertex_input_t
	{
		char semantic[32]	 = {};
		u8	 attribute_index = 0;
		u8	 pad[3]			 = {};
	};

	/// <summary>[Engine Internal] Binary header prefixing every compiled Metal shader stage blob stored in cooked <c>SHDM</c> caches.</summary>
	struct metal_shader_blob_header_t
	{
		u32 magic			   = METAL_SHADER_BLOB_MAGIC;
		u32 version			   = METAL_SHADER_BLOB_VERSION;
		u32 tg_size[3]		   = {};
		u32 flags			   = 0;
		u32 entry_name_len	   = 0;
		u32 vertex_input_count = 0;
		u32 metallib_size	   = 0;
	};

	/// <summary>[Engine Internal] Parsed view over a serialized Metal shader stage blob.</summary>
	struct metal_shader_blob_view_t
	{
		const metal_shader_blob_header_t*  header		 = nullptr;
		const char*						   entry_name	 = nullptr;
		const metal_shader_vertex_input_t* vertex_inputs = nullptr;
		const u8*						   metallib_data = nullptr;
		u32								   metallib_size = 0;
	};

	/// <summary>[Engine Internal] Validates and decodes a cooked Metal shader stage blob into <paramref name="out_view"/>.</summary>
	inline bool parse_metal_shader_blob(span_t<const u8> blob, metal_shader_blob_view_t& out_view)
	{
		out_view = {};

		if (blob.data == nullptr || blob.size < sizeof(metal_shader_blob_header_t))
			return false;

		const metal_shader_blob_header_t* header = reinterpret_cast<const metal_shader_blob_header_t*>(blob.data);

		if (header->magic != METAL_SHADER_BLOB_MAGIC || header->version != METAL_SHADER_BLOB_VERSION)
			return false;

		const size_t entry_bytes  = static_cast<size_t>(header->entry_name_len) + 1u;
		const size_t input_bytes  = static_cast<size_t>(header->vertex_input_count) * sizeof(metal_shader_vertex_input_t);
		const size_t header_total = sizeof(metal_shader_blob_header_t) + entry_bytes + input_bytes;

		if (header_total > blob.size || blob.size - header_total < header->metallib_size)
			return false;

		const u8* cursor = blob.data + sizeof(metal_shader_blob_header_t);

		if (cursor[header->entry_name_len] != '\0')
			return false;

		out_view.header		   = header;
		out_view.entry_name	   = reinterpret_cast<const char*>(cursor);
		out_view.vertex_inputs = header->vertex_input_count > 0 ? reinterpret_cast<const metal_shader_vertex_input_t*>(cursor + entry_bytes) : nullptr;
		out_view.metallib_data = cursor + entry_bytes + input_bytes;
		out_view.metallib_size = header->metallib_size;
		return true;
	}
}
