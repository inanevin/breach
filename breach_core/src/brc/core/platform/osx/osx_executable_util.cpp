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

#include "core/platform/executable_util.hpp"

#include "core/data/ostream.hpp"
#include "core/data/string_view.hpp"
#include "core/gfx/common/texture_buffer.hpp"
#include "core/gfx/util/image_util.hpp"
#include "core/io/file_system.hpp"
#include "core/io/log.hpp"
#include "core/memory/memory.hpp"
#include "core/serialization/serialization.hpp"

#include <algorithm>
#include <fstream>

namespace brc
{
	namespace
	{
		struct icns_entry_spec_t
		{
			char   type[4]	  = {};
			size_t size_index = 0;
		};

		void write_be32(ostream_t& stream, u32 value)
		{
			const u8 bytes[4] = {
				static_cast<u8>((value >> 24) & 0xFFu),
				static_cast<u8>((value >> 16) & 0xFFu),
				static_cast<u8>((value >> 8) & 0xFFu),
				static_cast<u8>(value & 0xFFu),
			};

			stream.write_raw(bytes, sizeof(bytes));
		}

		string_t resolve_bundle_root(const string_t& path)
		{
			string_t normalized = path;
			file_system_t::fix_path(normalized);

			while (normalized.size() > 1 && normalized.back() == '/')
				normalized.pop_back();

			const string_view_t app_suffix = ".app";

			if (normalized.ends_with(app_suffix))
				return normalized + "/";

			const size_t marker = normalized.find(".app/");

			if (marker != string_t::npos)
				return normalized.substr(0, marker + app_suffix.size()) + "/";

			return {};
		}
	}

	bool executable_util_t::set_icon(const char* executable_path, const char* image_path, string_t& diagnostics)
	{
		diagnostics.resize(0);

		vec2u16_t source_size = vec2u16_t::zero;
		u8* const source	  = static_cast<u8*>(image_util_t::load_from_file_ch(image_path, source_size, 4));

		if (source == nullptr)
		{
			diagnostics = string_t("Failed to read executable icon image: ") + image_path;
			return false;
		}

		if (source_size.x == 0 || source_size.y == 0)
		{
			image_util_t::free(source);
			diagnostics = string_t("Invalid executable icon image dimensions: ") + image_path;
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		constexpr u16 unique_sizes[] = {32, 64, 128, 256, 512, 1024};

		const icns_entry_spec_t specs[] = {
			{{'i', 'c', '1', '1'}, 0},
			{{'i', 'c', '1', '2'}, 1},
			{{'i', 'c', '0', '7'}, 2},
			{{'i', 'c', '1', '3'}, 3},
			{{'i', 'c', '0', '8'}, 3},
			{{'i', 'c', '1', '4'}, 4},
			{{'i', 'c', '0', '9'}, 4},
			{{'i', 'c', '1', '0'}, 5},
		};

		ostream_t	 images[std::size(unique_sizes)] = {};
		vector_t<u8> resized_pixels					 = {};
		vector_t<u8> icon_pixels					 = {};

		resized_pixels.reserve(1024 * 1024 * 4);
		icon_pixels.reserve(1024 * 1024 * 4);

		for (size_t index = 0; index < std::size(unique_sizes); ++index)
		{
			const u16		size		 = unique_sizes[index];
			const u32		longest_side = std::max(source_size.x, source_size.y);
			const vec2u16_t resized_size{
				.x = static_cast<u16>(std::max(1u, static_cast<u32>(source_size.x) * size / longest_side)),
				.y = static_cast<u16>(std::max(1u, static_cast<u32>(source_size.y) * size / longest_side)),
			};

			resized_pixels.resize(static_cast<size_t>(resized_size.x) * resized_size.y * 4);

			const bool resized = image_util_t::resize_rgba8({.data = source, .size = static_cast<size_t>(source_size.x) * source_size.y * 4}, source_size, {.data = resized_pixels.data(), .size = resized_pixels.size()}, resized_size);

			if (!resized)
			{
				diagnostics = string_t("Failed to resize executable icon image: ") + image_path;
				break;
			}

			icon_pixels.resize(static_cast<size_t>(size) * size * 4);
			BRC_MEMSET(icon_pixels.data(), 0, icon_pixels.size());

			const u32 offset_x	= (size - resized_size.x) / 2;
			const u32 offset_y	= (size - resized_size.y) / 2;
			const u32 row_bytes = static_cast<u32>(resized_size.x) * 4;

			for (u32 row = 0; row < resized_size.y; ++row)
				BRC_MEMCPY(icon_pixels.data() + ((row + offset_y) * size + offset_x) * 4, resized_pixels.data() + row * row_bytes, row_bytes);

			const texture_buffer_t buffer{
				.pixels	   = icon_pixels.data(),
				.data_size = static_cast<u32>(icon_pixels.size()),
				.row_pitch = static_cast<u32>(size) * 4,
				.size	   = {.x = size, .y = size},
				.bpp	   = 4,
			};

			if (!image_util_t::write_png(buffer, 4, images[index]))
			{
				diagnostics = string_t("Failed to encode executable icon image: ") + image_path;
				break;
			}
		}

		image_util_t::free(source);

		if (!diagnostics.empty())
		{
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		u32 total_bytes = 8;

		for (size_t index = 0; index < std::size(specs); ++index)
			total_bytes += 8u + static_cast<u32>(images[specs[index].size_index].get_size());

		ostream_t icns = {};
		const u8  magic[4]{'i', 'c', 'n', 's'};
		icns.write_raw(magic, sizeof(magic));
		write_be32(icns, total_bytes);

		for (size_t index = 0; index < std::size(specs); ++index)
		{
			const ostream_t& img		= images[specs[index].size_index];
			const u32		 chunk_size = 8u + static_cast<u32>(img.get_size());
			icns.write_raw(reinterpret_cast<const u8*>(specs[index].type), 4);
			write_be32(icns, chunk_size);
			icns.write_raw(img.get_raw(), img.get_size());
		}

		string_t	   target_icns = executable_path;
		const string_t bundle_root = resolve_bundle_root(target_icns);

		if (!target_icns.ends_with(".icns"))
		{
			if (bundle_root.empty())
			{
				diagnostics = string_t("macOS icon target must be a .app bundle or .icns path: ") + executable_path;
				BRC_ERR("{0}", diagnostics);
				return false;
			}

			const string_t resources_dir = bundle_root + "Contents/Resources/";

			if (!file_system_t::ensure_directory(resources_dir.c_str()))
			{
				diagnostics = string_t("Failed to create bundle Resources directory: ") + resources_dir;
				BRC_ERR("{0}", diagnostics);
				return false;
			}

			target_icns = resources_dir + "AppIcon.icns";
		}

		std::ofstream out(target_icns.c_str(), std::ios::binary | std::ios::trunc);

		if (!out)
		{
			diagnostics = string_t("Failed to open icon output file: ") + target_icns;
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		out.write(reinterpret_cast<const char*>(icns.get_raw()), static_cast<std::streamsize>(icns.get_size()));

		if (!out.good())
		{
			diagnostics = string_t("Failed to write icon output file: ") + target_icns;
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		return true;
	}
}
