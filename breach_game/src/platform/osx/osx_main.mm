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

#include "game.hpp"

#include <brc/core/platform/process.hpp>
#include <brc/core/io/error_reporting.hpp>

#include <exception>

int main(int argc, char** argv)
{
	@autoreleasepool
	{
		brc::error_reporting_t& reporting = brc::error_reporting_t::get();

		if (!reporting.init("Game"))
		{
			brc::process_t::message_box("Breach Game", "Failed to initialize error reporting.");
			return 1;
		}

		try
		{
			brc::game_t game = {};

			if (!game.init())
			{
				brc::process_t::message_box("Breach Game", game.get_init_failure_reason());
				reporting.uninit();
				return 1;
			}

			game.run();
			game.uninit();
			reporting.uninit();
			return 0;
		}
		catch (const std::exception& error)
		{
			reporting.report_crash(error.what());
		}
		catch (...)
		{
			reporting.report_crash("Unhandled non-standard C++ exception.");
		}
	}
}
