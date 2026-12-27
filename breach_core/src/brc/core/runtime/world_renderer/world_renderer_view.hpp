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

#include "core/math/frustum.hpp"
#include "core/math/mat4x4.hpp"
#include "core/math/vec3f.hpp"

namespace brc
{
	/// <summary>
	/// Evaluated per-frame camera view/projection matrices, inverses, and culling frustum for a rendered view.
	/// </summary>
	struct BRC_API world_renderer_view_t
	{
		frustum_t frustum		= {};
		mat4x4_t  view			= mat4x4_t::identity;
		mat4x4_t  inv_view		= mat4x4_t::identity;
		mat4x4_t  proj			= mat4x4_t::identity;
		mat4x4_t  inv_proj		= mat4x4_t::identity;
		mat4x4_t  view_proj		= mat4x4_t::identity;
		mat4x4_t  inv_view_proj = mat4x4_t::identity;
		vec3f_t	  pos			= vec3f_t::zero;
		f32		  near_plane	= 0.0f;
		f32		  far_plane		= 0.0f;
		f32		  fov_rads		= 0.0f;
	};
}
