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

#include <brc/core/data/string.hpp>
#include <brc/core/vendor/nhlohmann/json_fwd.hpp>

namespace brc
{
	/// <summary>
	/// [Engine Internal] Dispatches Phase 3 scene, world, entity, component, and prefab MCP methods on the main editor thread.
	/// Returns <c>true</c> if <paramref name="method"/> was recognized and handled (setting <paramref name="out_ok"/> and either <paramref name="out_result"/> or <paramref name="out_error"/>).
	/// </summary>
	bool editor_mcp_dispatch_scene_method(const string_t& method, const nlohmann::json& params, bool& out_ok, nlohmann::json& out_result, string_t& out_error);
}
