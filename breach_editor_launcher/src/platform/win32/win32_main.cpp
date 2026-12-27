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
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <brc/editor/editor_app.hpp>
#include <brc/core/platform/process.hpp>
#include <brc/core/io/error_reporting.hpp>
#include <brc/core/io/log.hpp>

int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPSTR pCmdLine, _In_ int nCmdShow)
{
	brc::error_reporting_t& reporting = brc::error_reporting_t::get();

	if (!reporting.init("Editor"))
	{
		brc::process_t::message_box("Breach Editor", "Failed to initialize error reporting.");
		return 1;
	}

	try
	{
#ifdef BRC_DEBUG
		AllocConsole();
#endif

		brc::editor_app_t& app = brc::editor_app_t::get();

		if (!app.init())
		{
			BRC_ERR("failed initializing editor app");
			brc::process_t::message_box("Breach Editor", "Failed to initialize the editor. Check the error log.");
			reporting.uninit();
#ifdef BRC_DEBUG
			FreeConsole();
#endif
			return 1;
		}

		app.uninit();
		reporting.uninit();
#ifdef BRC_DEBUG
		FreeConsole();
#endif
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
