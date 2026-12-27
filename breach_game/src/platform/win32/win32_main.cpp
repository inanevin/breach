#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include "game.hpp"

#include <brc/core/platform/process.hpp>
#include <brc/core/io/error_reporting.hpp>

#include <Windows.h>

int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPSTR pCmdLine, _In_ int nCmdShow)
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
