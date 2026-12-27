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

#include "editor/editor_exports.hpp"

#include <brc/core/data/hash_map.hpp>
#include <brc/core/math/mat4x3.hpp>
#include <brc/core/runtime/world/engine_components.hpp>
#include <brc/core/vendor/nhlohmann/json_fwd.hpp>

namespace brc
{
	struct editor_blockout_recipe_t
	{
		component_blockout_brush_t brush	 = {};
		mat4x3_t				   matrix	 = mat4x3_t::identity;
		resource_handle_t		   mesh		 = NULL_RESOURCE_HANDLE;
		resource_handle_t		   collision = NULL_RESOURCE_HANDLE;

		bool read(const nlohmann::json& component, const nlohmann::json& entities, hash_map_t<entity_guid_t, mat4x3_t>& matrices);
	};

	class BRC_EDITOR_API editor_blockout_resources_t final
	{
	public:
		editor_blockout_resources_t() = delete;

		/// <summary>Builds missing blockout mesh and collision binaries from a parsed world or prefab. Existing binaries are left untouched.</summary>
		static bool ensure_cached(sid_t descriptor, const nlohmann::json& source, const char* cache_dir);
	};
}
