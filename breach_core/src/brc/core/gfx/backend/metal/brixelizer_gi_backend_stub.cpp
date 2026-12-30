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

#include "core/gfx/common/brixelizer_gi_backend.hpp"
#include "core/io/log.hpp"
#include "core/math/vec2u16.hpp"

namespace brc
{
	brixelizer_gi_backend_t::~brixelizer_gi_backend_t()
	{
		uninit();
	}

	bool brixelizer_gi_backend_t::is_supported()
	{
		return false;
	}

	bool brixelizer_gi_backend_t::init(vec2u16_t resolution, const brixelizer_gi_settings_t& config)
	{
		BRC_WARN("FidelityFX Brixelizer GI is not supported on macOS; disabling GI");
		return false;
	}

	void brixelizer_gi_backend_t::uninit()
	{
	}

	bool brixelizer_gi_backend_t::begin_frame(u32 frame)
	{
		return false;
	}

	bool brixelizer_gi_backend_t::create_instance(const brixelizer_gi_instance_desc_t& desc, brixelizer_gi_instance_t& instance)
	{
		instance = {};
		return false;
	}

	bool brixelizer_gi_backend_t::destroy_instance(brixelizer_gi_instance_t& instance)
	{
		instance = {};
		return false;
	}

	bool brixelizer_gi_backend_t::dispatch(gfx_handle_t command, const brixelizer_gi_dispatch_t& desc)
	{
		return false;
	}
}
