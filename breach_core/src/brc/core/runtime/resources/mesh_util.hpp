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

#include "core/data/span.hpp"
#include "core/runtime/resources/mesh_def.hpp"

namespace brc
{
	class mat4x3_t;

	/// <summary>
	/// Geometry processing helpers for computing MikkTSpace tangents, optimizing vertex/index cache locality, and baking transforms into mesh primitives.
	/// </summary>
	class BRC_API mesh_util_t final
	{
	public:
		/// <summary>Generates per-triangle flat normals by expanding shared vertices for a static mesh primitive.</summary>
		static bool generate_flat_normals(primitive_static_def_t& primitive);

		/// <summary>Generates per-triangle flat normals by expanding shared vertices for a skinned mesh primitive.</summary>
		static bool generate_flat_normals(primitive_skinned_def_t& primitive);

		/// <summary>Generates per-vertex tangent vectors (with bitangent sign in <c>w</c>) for a static mesh primitive.</summary>
		static bool generate_tangents(primitive_static_def_t& primitive);

		/// <summary>Generates static mesh tangents using caller-provided storage for two vectors per vertex.</summary>
		static bool generate_tangents(primitive_static_def_t& primitive, span_t<vec3f_t> scratch);

		/// <summary>Generates per-vertex tangent vectors (with bitangent sign in <c>w</c>) for a skinned mesh primitive.</summary>
		static bool generate_tangents(primitive_skinned_def_t& primitive);

		/// <summary>Runs vertex deduplication, vertex cache, overdraw, and vertex fetch optimization on a static mesh primitive.</summary>
		static void optimize(primitive_static_def_t& primitive);

		/// <summary>Runs vertex deduplication, vertex cache, overdraw, and vertex fetch optimization on a skinned mesh primitive.</summary>
		static void optimize(primitive_skinned_def_t& primitive);

		/// <summary>Transforms positions, normals, and tangents of a static mesh primitive in place by <paramref name="matrix"/>.</summary>
		static void transform(primitive_static_def_t& primitive, const mat4x3_t& matrix);

		/// <summary>Transforms skinned geometry into the shared skeleton's bind space.</summary>
		static void transform(primitive_skinned_def_t& primitive, const mat4x3_t& matrix);
	};
}
