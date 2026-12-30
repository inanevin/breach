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

#include "core/platform/time.hpp"
#include "core/io/log.hpp"

#include <ctime>
#include <sched.h>

namespace brc
{
	mach_timebase_info_data_t time_t::s_timebaseInfo = {};

	void time_t::init()
	{
		if (s_timebaseInfo.denom == 0)
		{
			if (mach_timebase_info(&s_timebaseInfo) != KERN_SUCCESS || s_timebaseInfo.denom == 0)
				BRC_ERR("mach_timebase_info failed");
		}
	}

	void time_t::uninit()
	{
	}

	i64 time_t::get_cpu_cycles()
	{
		return static_cast<i64>(mach_absolute_time());
	}

	i64 time_t::get_cpu_microseconds()
	{
		const __int128 cycles = static_cast<__int128>(mach_absolute_time());
		const __int128 numer  = static_cast<__int128>(s_timebaseInfo.numer);
		const __int128 denom  = static_cast<__int128>(s_timebaseInfo.denom) * 1000;
		return static_cast<i64>((cycles * numer) / denom);
	}

	double time_t::get_cpu_seconds()
	{
		const double cycles = static_cast<double>(mach_absolute_time());
		const double scale	= static_cast<double>(s_timebaseInfo.numer) / (static_cast<double>(s_timebaseInfo.denom) * 1000000000.0);
		return cycles * scale;
	}

	double time_t::get_delta_seconds(i64 from_cycles, i64 to_cycles)
	{
		const double delta = static_cast<double>(to_cycles - from_cycles);
		const double scale = static_cast<double>(s_timebaseInfo.numer) / (static_cast<double>(s_timebaseInfo.denom) * 1000000000.0);
		return delta * scale;
	}

	i64 time_t::get_delta_microseconds(i64 from_cycles, i64 to_cycles)
	{
		const __int128 delta = static_cast<__int128>(to_cycles - from_cycles);
		const __int128 numer = static_cast<__int128>(s_timebaseInfo.numer);
		const __int128 denom = static_cast<__int128>(s_timebaseInfo.denom) * 1000;
		return static_cast<i64>((delta * numer) / denom);
	}

	void time_t::throttle(i64 microseconds)
	{
		if (microseconds < 0)
			return;

		i64		  now	 = get_cpu_microseconds();
		const i64 target = now + microseconds;

		for (;;)
		{
			now = get_cpu_microseconds();

			if (now >= target)
				break;

			const i64 diff = target - now;

			if (diff > 2000)
			{
				const u32 ms = static_cast<u32>(static_cast<double>(diff - 2000) / 1000.0);
				go_to_sleep(ms);
			}
			else
				go_to_sleep(0);
		}
	}

	void time_t::go_to_sleep(u32 milliseconds)
	{
		if (milliseconds == 0)
		{
			yield_thread();
			return;
		}

		timespec request{
			.tv_sec	 = static_cast<::time_t>(milliseconds / 1000u),
			.tv_nsec = static_cast<long>((milliseconds % 1000u) * 1000000u),
		};

		nanosleep(&request, nullptr);
	}

	void time_t::yield_thread()
	{
#if defined(__aarch64__)
		__builtin_arm_yield();
#else
		sched_yield();
#endif
	}
}
