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
#include <brc/core/runtime/plugin/game_plugin_api.hpp>

#ifdef BRC_PLATFORM_WINDOWS
#define BRC_GAME_PLUGIN_ENTRY extern "C" __declspec(dllexport)
#else
#define BRC_GAME_PLUGIN_ENTRY extern "C" __attribute__((visibility("default")))
#endif

BRC_GAME_PLUGIN_ENTRY const brc::game_plugin_descriptor_t* brc_get_game_plugin()
{
	static constexpr brc::game_plugin_descriptor_t descriptor{
#ifdef BRC_EDITOR
		.editor = true,
#endif
		.register_callbacks = game::register_callbacks,
	};

	return &descriptor;
}
