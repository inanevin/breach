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

#include "core/memory/memory_tracer.hpp"

#ifdef BRC_USE_MEMORY_TRACER

#include "core/memory/memory.hpp"
#include "core/io/assert.hpp"
#include "core/io/file_system.hpp"
#include "core/io/log.hpp"
#include "core/platform/process.hpp"
#include <tracy/Tracy.hpp>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <iostream>

#ifdef BRC_PLATFORM_WINDOWS
#include <Windows.h>
#include <DbgHelp.h>

#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "DbgHelp.lib")
#endif

namespace brc
{
#ifdef BRC_PLATFORM_WINDOWS
	namespace
	{
		void print(u32 n)
		{
			const size_t bufferSize = 256;
			char*		 buffer_t	= static_cast<char*>(malloc(bufferSize));
			if (!buffer_t)
				return;
			const int written = snprintf(buffer_t, bufferSize, " %d\n", n);

			if (written > 0 && static_cast<size_t>(written) < bufferSize)
			{
				WriteConsole(GetStdHandle(STD_OUTPUT_HANDLE), buffer_t, static_cast<DWORD>(written), NULL, NULL);
			}
		}
	}
#endif

	void memory_tracer_t::on_allocation(void* ptr, size_t sz)
	{
		if (ptr == nullptr)
			return;

#ifdef BRC_PLATFORM_WINDOWS
		LOCK_GUARD(_allocation_mtx);

		BRC_ASSERT(_allocations.find(ptr) == _allocations.end());
		memory_track_t& track = _allocations[ptr];
		track.ptr			  = ptr;
		track.size			  = sz;
		capture_trace(track);
#endif

		TracyAlloc(ptr, sz);
	}

	void memory_tracer_t::on_free(void* ptr)
	{
		if (ptr == nullptr)
			return;

#ifdef BRC_PLATFORM_WINDOWS
		LOCK_GUARD(_allocation_mtx);

		auto it = _allocations.find(ptr);

		if (it == _allocations.end())
			return;

		TracyFree(ptr);

		_allocations.erase(it);
#else
		TracyFree(ptr);
#endif
	}

	memory_tracer_t::~memory_tracer_t()
	{
#ifdef BRC_PLATFORM_WINDOWS
		HANDLE process = GetCurrentProcess();
		SymCleanup(process);
		check_leaks();
#endif
	}

#ifdef BRC_PLATFORM_WINDOWS
	void memory_tracer_t::capture_trace(memory_track_t& track)
	{
		track.stack_size = CaptureStackBackTrace(3, MEMORY_STACK_TRACE_SIZE, track.stack, nullptr);
	}

	void memory_tracer_t::check_leaks()
	{
		constexpr size_t MAX_MESSAGE_BOX_LEAKS = 16;
		constexpr size_t MAX_STDERR_LEAKS	   = 128;

		size_t total_leak = 0;

		for (const auto& [ptr, alloc] : _allocations)
			total_leak += alloc.size;

		if (total_leak == 0)
			return;

		const size_t	   total_count = _allocations.size();
		std::ostringstream summary;
		summary << "Total: " << total_leak << " bytes, " << (static_cast<double>(total_leak) / static_cast<double>(1024 * 1024)) << " mbs (" << total_count << " allocations)\n";

		std::ostringstream stderr_stream;
		std::ostringstream msg_box_stream;

		HANDLE		process = GetCurrentProcess();
		static bool inited	= false;

		if (!inited)
		{
			inited = true;
			SymInitialize(process, nullptr, TRUE);
		}

		void* symbolAll = calloc(sizeof(SYMBOL_INFO) + MAX_SYM_NAME * sizeof(TCHAR), 1);

		if (symbolAll == NULL)
			return;

		SYMBOL_INFO* symbol	 = static_cast<SYMBOL_INFO*>(symbolAll);
		symbol->MaxNameLen	 = 255;
		symbol->SizeOfStruct = sizeof(SYMBOL_INFO);

		IMAGEHLP_LINE64* line = static_cast<IMAGEHLP_LINE64*>(std::malloc(sizeof(IMAGEHLP_LINE64)));

		if (line == NULL)
		{
			std::free(symbolAll);
			return;
		}

		line->SizeOfStruct = sizeof(IMAGEHLP_LINE64);

		size_t shown = 0;

		for (const auto& [ptr, alloc] : _allocations)
		{
			if (shown >= MAX_STDERR_LEAKS)
				break;

			std::ostringstream entry_stream;
			entry_stream << "=== Leak #" << (shown + 1) << " (" << alloc.size << " bytes) ===\n";

			DWORD displacement = 0;

			for (int i = 0; i < alloc.stack_size; ++i)
			{
				entry_stream << "------ Stack Trace " << i << "------\n";

				DWORD64 address = (DWORD64)(alloc.stack[i]);

				SymFromAddr(process, address, NULL, symbol);

				if (SymGetLineFromAddr64(process, address, &displacement, line))
				{
					entry_stream << "Location:" << line->FileName << "\n";
					entry_stream << "Symbol:" << symbol->Name << "\n";
					entry_stream << "Line:" << line->LineNumber << "\n";
					entry_stream << "SymbolAddr:" << symbol->Address << "\n";
				}
				else
				{
					entry_stream << "Symbol:" << symbol->Name << "\n";
					entry_stream << "SymbolAddr:" << symbol->Address << "\n";
				}

				IMAGEHLP_MODULE64 moduleInfo;
				moduleInfo.SizeOfStruct = sizeof(moduleInfo);
				if (::SymGetModuleInfo64(process, symbol->ModBase, &moduleInfo))
					entry_stream << "Module:" << moduleInfo.ModuleName << "\n";
			}

			entry_stream << "\n";

			const std::string entry_text = entry_stream.str();
			stderr_stream << entry_text;

			if (shown < MAX_MESSAGE_BOX_LEAKS)
				msg_box_stream << entry_text;

			++shown;
		}

		std::free(line);
		std::free(symbolAll);

		if (total_count > MAX_STDERR_LEAKS)
			stderr_stream << "... and " << (total_count - MAX_STDERR_LEAKS) << " more allocation(s) omitted.\n";

		std::fprintf(stderr, "Leak detected!\n%s\n%s", summary.str().c_str(), stderr_stream.str().c_str());
		std::fflush(stderr);

		if (total_count > MAX_MESSAGE_BOX_LEAKS)
			msg_box_stream << "... and " << (total_count - MAX_MESSAGE_BOX_LEAKS) << " more allocation(s) (see stderr for additional traces).\n";

		const std::string head = summary.str() + "\n" + msg_box_stream.str();
		process_t::message_box("Leak detected!", head.c_str());

		__debugbreak();
	}
#endif
}

#endif
