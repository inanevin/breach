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

#ifdef BRC_PLATFORM_WINDOWS
#include "core/gfx/backend/dx12/dx12_backend.hpp"
#elif defined(BRC_PLATFORM_OSX)
#include "core/gfx/backend/metal/metal_backend.hpp"
#endif

namespace brc
{
#ifndef BEGIN_DEBUG_EVENT
#ifdef BRC_PROFILE
#define BEGIN_DEBUG_EVENT(backend, CMD_BUF, LABEL) backend->cmd_begin_event(CMD_BUF, LABEL)
#define END_DEBUG_EVENT(backend, CMD_BUF)		   backend->cmd_end_event(CMD_BUF)
#else
#define BEGIN_DEBUG_EVENT(backend, CMD_BUF, LABEL)
#define END_DEBUG_EVENT(backend, CMD_BUF)
#endif
#endif

#ifdef BRC_PLATFORM_WINDOWS
	/// <summary>Platform alias resolving to the active low-level graphics backend implementation (<see cref="dx12_backend_t"/> on Windows).</summary>
	using gfx_backend_t = dx12_backend_t;
#elif defined(BRC_PLATFORM_OSX)
	/// <summary>Platform alias resolving to the active low-level graphics backend implementation (<see cref="metal_backend_t"/> on macOS).</summary>
	using gfx_backend_t = metal_backend_t;
#endif

}
