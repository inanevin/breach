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
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#endif

#include <brc/core/data/vector.hpp>
#include <brc/core/data/fixed_vector.hpp>
#include <brc/core/data/hash_map.hpp>
#include <brc/core/data/string.hpp>
#include <brc/core/data/mutex.hpp>
#include <brc/core/data/string_view.hpp>
#include <brc/core/data/frame_vector.hpp>
#include <brc/core/data/frame_string.hpp>

#include <brc/core/io/log.hpp>
#include <brc/core/io/file_system.hpp>

#include <brc/core/vendor/nhlohmann/json.hpp>
