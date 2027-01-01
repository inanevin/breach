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

#include "core/gfx/util/render_util.hpp"

#include "core/io/assert.hpp"
#include "core/math/math.hpp"
#include "core/math/vec2u16.hpp"
#include "core/math/vec4f.hpp"

namespace brc
{
#define WORLD_RENDER_RESOLUTION_MIN 64
#define WORLD_RENDER_RESOLUTION_MAX 8192

	void render_util_t::ensure_world_resolution(vec2u16_t& resolution)
	{
		resolution.x = static_cast<u16>(math::clamp<u32>(resolution.x, WORLD_RENDER_RESOLUTION_MIN, WORLD_RENDER_RESOLUTION_MAX));
		resolution.y = static_cast<u16>(math::clamp<u32>(resolution.y, WORLD_RENDER_RESOLUTION_MIN, WORLD_RENDER_RESOLUTION_MAX));
	}

	vec2u16_t render_util_t::get_scaled_world_resolution(vec2u16_t window_size, f32 scale)
	{
		BRC_ASSERT(window_size.x != 0 && window_size.y != 0);
		BRC_ASSERT(scale > 0.0f && std::isfinite(scale));

		const f32 min_scale = static_cast<f32>(WORLD_RENDER_RESOLUTION_MIN) / math::min(window_size.x, window_size.y);
		const f32 max_scale = static_cast<f32>(WORLD_RENDER_RESOLUTION_MAX) / math::max(window_size.x, window_size.y);
		const f32 factor	= math::min(math::max(scale, min_scale), max_scale);

		return {
			static_cast<u16>(math::max<f32>(WORLD_RENDER_RESOLUTION_MIN, math::round(window_size.x * factor))),
			static_cast<u16>(math::max<f32>(WORLD_RENDER_RESOLUTION_MIN, math::round(window_size.y * factor))),
		};
	}

	vec4f_t render_util_t::get_fitted_viewport(vec2u16_t source, vec2u16_t destination)
	{
		BRC_ASSERT(source.x != 0 && source.y != 0);
		BRC_ASSERT(destination.x != 0 && destination.y != 0);

		const f32 scale	 = math::min(static_cast<f32>(destination.x) / source.x, static_cast<f32>(destination.y) / source.y);
		const f32 width	 = math::max(1.0f, math::round(source.x * scale));
		const f32 height = math::max(1.0f, math::round(source.y * scale));

		return {
			math::floor((destination.x - width) * 0.5f),
			math::floor((destination.y - height) * 0.5f),
			width,
			height,
		};
	}
}
