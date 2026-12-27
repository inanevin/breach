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

#include "editor/editor_project.hpp"
#include "editor/editor_settings.hpp"

#include <brc/core/common/size_definitions.hpp>

namespace brc
{
	struct editor_command_project_settings_data_t
	{
		editor_project_settings_data_t project = {};
		editor_settings_configurable_t editor  = {};

		bool operator==(const editor_command_project_settings_data_t&) const = default;
	};

	class BRC_EDITOR_API editor_command_project_settings_t final
	{
	public:
		editor_command_project_settings_t() = delete;

		static editor_command_project_settings_data_t read();
		static void									  apply(const editor_command_project_settings_data_t& settings);
		static bool									  edit(const editor_command_project_settings_data_t& previous, const editor_command_project_settings_data_t& post);
	};
}
