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

#include "core/common/brc_exports.hpp"
#include "core/common/size_definitions.hpp"

namespace brc
{
	struct vec2u16_t;
	struct vec4f_t;

	/// <summary>Small rendering utility helpers.</summary>
	class BRC_API render_util_t final
	{
	public:
		/// <summary>Clamps both components of <paramref name="resolution"/> in place to the supported world render target range [64, 8192] pixels.</summary>
		static void ensure_world_resolution(vec2u16_t& resolution);

		/// <summary>Scales a nonzero window size uniformly, rounding to whole pixels within world render target limits.</summary>
		static vec2u16_t get_scaled_world_resolution(vec2u16_t window_size, f32 scale);

		/// <summary>Returns the centered, aspect-preserving pixel rectangle (x, y, width, height) for nonzero source and destination sizes.</summary>
		static vec4f_t get_fitted_viewport(vec2u16_t source, vec2u16_t destination);
	};
}
