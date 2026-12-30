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

#include "core/common/size_definitions.hpp"
#ifdef BRC_PLATFORM_OSX
#include <dispatch/dispatch.h>
#else
#include <algorithm>
#include <execution>
#endif

namespace brc::parallel_util
{
#define PARALLEL_RANGE_MAX_CHUNKS 128

	/// <summary>
	/// Invokes <c>fn(u32 index)</c> for each index in <c>[0, count)</c> in parallel using the platform's parallel dispatch backend (<c>std::execution::par</c> on Windows; GCD <c>dispatch_apply_f</c> on macOS).
	/// Runs inline on the calling thread when <paramref name="count"/> is less than 2.
	/// </summary>
	template <typename F> void for_each_index(u32 count, const F& fn)
	{
		if (count == 0)
			return;

		if (count == 1)
		{
			fn(0);
			return;
		}

#ifdef BRC_PLATFORM_OSX
		dispatch_apply_f(
			count,
			dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0),
			const_cast<F*>(&fn),
			[](void* context, size_t index) { (*static_cast<const F*>(context))(static_cast<u32>(index)); });
#else
		for (u32 offset = 0; offset < count; offset += PARALLEL_RANGE_MAX_CHUNKS)
		{
			const u32 remaining								 = count - offset;
			const u32 batch									 = remaining < PARALLEL_RANGE_MAX_CHUNKS ? remaining : PARALLEL_RANGE_MAX_CHUNKS;
			u32		  indices[PARALLEL_RANGE_MAX_CHUNKS] = {};

			for (u32 i = 0; i < batch; ++i)
				indices[i] = offset + i;

			std::for_each(std::execution::par, indices, indices + batch, [&](u32 index) { fn(index); });
		}
#endif
	}

	/// <summary>
	/// Splits <c>[0, count)</c> into at most <c>PARALLEL_RANGE_MAX_CHUNKS</c> contiguous chunks of at least <paramref name="min_items_per_chunk"/> items and invokes <c>fn(u32 begin, u32 end)</c> in parallel.
	/// Runs inline on the calling thread when fewer than 2 chunks are produced.
	/// </summary>
	template <typename F> void for_each_range(u32 count, u32 min_items_per_chunk, const F& fn)
	{
		const u32 available_chunks = count / min_items_per_chunk;
		const u32 chunk_count	   = available_chunks < PARALLEL_RANGE_MAX_CHUNKS ? available_chunks : PARALLEL_RANGE_MAX_CHUNKS;

		if (chunk_count < 2)
		{
			fn(0, count);
			return;
		}

		for_each_index(chunk_count, [&](u32 chunk_index) {
			const u32 begin = static_cast<u32>(static_cast<u64>(count) * chunk_index / chunk_count);
			const u32 end	= static_cast<u32>(static_cast<u64>(count) * (chunk_index + 1) / chunk_count);
			fn(begin, end);
		});
	}
}
