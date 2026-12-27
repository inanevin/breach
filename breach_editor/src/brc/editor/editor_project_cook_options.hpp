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

#include <brc/core/common/type_id.hpp>
#include <brc/core/data/vector.hpp>
#include <brc/core/math/vec2u16.hpp>
#include <brc/core/runtime/resources/resource_handle.hpp>

namespace brc
{
	struct editor_project_cook_options_t
	{
		vector_t<resource_handle_t> worlds			= {};
		vector_t<resource_handle_t> extra_resources = {};
		resource_handle_t			main_world		= NULL_RESOURCE_HANDLE;
		resource_handle_t			icon_texture	= NULL_RESOURCE_HANDLE;
		vec2u16_t					resolution		= {1920, 1080};
		bool						is_borderless	= true;
		bool						is_fullscreen	= false;
	};

	BRC_DEFINE_TYPE_ID(editor_project_cook_options_t);

	struct editor_project_cook_options_reflection_t
	{
		editor_project_cook_options_reflection_t();
	};

}
