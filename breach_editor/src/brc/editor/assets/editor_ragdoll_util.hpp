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

namespace brc
{
	struct skeleton_def_t;
	struct ragdoll_def_t;

	class BRC_EDITOR_API editor_ragdoll_util_t final
	{
	public:
		editor_ragdoll_util_t()										   = delete;
		~editor_ragdoll_util_t()									   = delete;
		editor_ragdoll_util_t(const editor_ragdoll_util_t&)			   = delete;
		editor_ragdoll_util_t& operator=(const editor_ragdoll_util_t&) = delete;

		// -----------------------------------------------------------------------------
		// impl
		// -----------------------------------------------------------------------------

		static bool generate(const skeleton_def_t& skeleton, ragdoll_def_t& ragdoll);
	};
}
