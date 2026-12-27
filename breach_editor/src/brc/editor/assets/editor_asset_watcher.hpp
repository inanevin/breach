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

#include <brc/core/common/size_definitions.hpp>
#include <brc/core/data/frame_vector.hpp>
#include <brc/core/data/span.hpp>
#include <brc/core/data/string.hpp>

namespace brc
{
	class editor_asset_manager_t;
	class editor_asset_operations_t;
	struct editor_asset_t;
	struct editor_file_change_t;

	// One batch lives entirely within the current frame. The manager owns the persistent indices.
	class editor_asset_watcher_t final
	{
	public:
		explicit editor_asset_watcher_t(editor_asset_manager_t& manager);
		~editor_asset_watcher_t()										 = default;
		editor_asset_watcher_t(const editor_asset_watcher_t&)			 = delete;
		editor_asset_watcher_t& operator=(const editor_asset_watcher_t&) = delete;

		// -----------------------------------------------------------------------------
		// impl
		// -----------------------------------------------------------------------------

		void process(span_t<const editor_file_change_t> changes);

	private:
		void apply_file_change(const editor_file_change_t& change);
		bool is_source_extension(sid_t extension);
		void discover_file(const string_t& path, sid_t extension);
		void discover_folder(const string_t& path);
		void refresh_asset(editor_asset_t& asset);

	private:
		editor_asset_manager_t&	   _manager;
		editor_asset_operations_t& _operations;
		frame_vector_t<sid_t>	   _added		  = {};
		frame_vector_t<sid_t>	   _removed		  = {};
		frame_vector_t<sid_t>	   _moved		  = {};
		frame_vector_t<sid_t>	   _changed		  = {};
		frame_vector_t<sid_t>	   _sources		  = {};
		frame_vector_t<sid_t>	   _extensions	  = {};
		bool					   _check_shaders = false;
	};
}
