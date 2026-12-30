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
#include <fstream>
#include <sstream>
#include <iostream>

#ifdef BRC_PLATFORM_WINDOWS
#include <Windows.h>
#include <DbgHelp.h>

#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "DbgHelp.lib")
#elif defined(BRC_PLATFORM_OSX)
#include <dlfcn.h>
#include <execinfo.h>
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

		LOCK_GUARD(_allocation_mtx);

		BRC_ASSERT(_allocations.find(ptr) == _allocations.end());
		memory_track_t& track = _allocations[ptr];
		track.ptr			  = ptr;
		track.size			  = sz;
		capture_trace(track);

		TracyAlloc(ptr, sz);
	}

	void memory_tracer_t::on_free(void* ptr)
	{
		if (ptr == nullptr)
			return;

		LOCK_GUARD(_allocation_mtx);

		auto it = _allocations.find(ptr);

		if (it == _allocations.end())
		{
			// TracyFree(ptr);
			return;
		}

		TracyFree(ptr);

		_allocations.erase(it);
	}

	void memory_tracer_t::capture_trace(memory_track_t& track)
	{
#ifdef BRC_PLATFORM_WINDOWS
		track.stack_size = CaptureStackBackTrace(3, MEMORY_STACK_TRACE_SIZE, track.stack, nullptr);
#elif defined(BRC_PLATFORM_OSX)
		void*	  frames[MEMORY_STACK_TRACE_SIZE + 3] = {};
		const int captured							  = backtrace(frames, MEMORY_STACK_TRACE_SIZE + 3);
		const int skip								  = captured > 3 ? 3 : captured;
		const int count								  = captured - skip;
		track.stack_size							  = static_cast<unsigned short>(count);

		if (count > 0)
			BRC_MEMCPY(track.stack, frames + skip, static_cast<size_t>(count) * sizeof(void*));
#else
		track.stack_size = 0;
#endif
	}

	memory_tracer_t::~memory_tracer_t()
	{
#ifdef BRC_PLATFORM_WINDOWS
		HANDLE process = GetCurrentProcess();
		SymCleanup(process);
#endif

		check_leaks();
	}

	void memory_tracer_t::check_leaks()
	{
		std::ostringstream leak_stream;
		size_t			   total_leak = 0;

		for (auto& [ptr, alloc] : _allocations)
		{
			total_leak += alloc.size;

#ifdef BRC_PLATFORM_WINDOWS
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

			DWORD			 displacement;
			IMAGEHLP_LINE64* line = NULL;
			line				  = (IMAGEHLP_LINE64*)std::malloc(sizeof(IMAGEHLP_LINE64));

			if (line == NULL)
				return;

			line->SizeOfStruct = sizeof(IMAGEHLP_LINE64);

			bool not_valid = false;

			for (int i = 0; i < alloc.stack_size; ++i)
			{
				leak_stream << "------ Stack Trace " << i << "------\n";

				DWORD64 address = (DWORD64)(alloc.stack[i]);

				SymFromAddr(process, address, NULL, symbol);

				if (SymGetLineFromAddr64(process, address, &displacement, line))
				{
					const string_t fn = line->FileName;

					leak_stream << "Location:" << line->FileName << "\n";
					leak_stream << "Smybol:" << symbol->Name << "\n";
					leak_stream << "Line:" << line->LineNumber << "\n";
					leak_stream << "SymbolAddr:" << symbol->Address << "\n";
				}
				else
				{
					leak_stream << "Smybol:" << symbol->Name << "\n";
					leak_stream << "SymbolAddr:" << symbol->Address << "\n";
				}

				IMAGEHLP_MODULE64 moduleInfo;
				moduleInfo.SizeOfStruct = sizeof(moduleInfo);
				if (::SymGetModuleInfo64(process, symbol->ModBase, &moduleInfo))
					leak_stream << "Module:" << moduleInfo.ModuleName << "\n";
			}

			if (not_valid)
				continue;

			std::free(line);
			std::free(symbolAll);
#elif defined(BRC_PLATFORM_OSX)
			for (int i = 0; i < alloc.stack_size; ++i)
			{
				leak_stream << "------ Stack Trace " << i << "------\n";

				Dl_info info = {};

				if (dladdr(alloc.stack[i], &info) != 0)
				{
					if (info.dli_sname != nullptr)
						leak_stream << "Symbol:" << info.dli_sname << "\n";

					if (info.dli_fname != nullptr)
						leak_stream << "Module:" << info.dli_fname << "\n";
				}

				leak_stream << "Address:" << alloc.stack[i] << "\n";
			}
#endif

			leak_stream << "\n";
			leak_stream << "\n";
		}

		if (total_leak != 0)
		{
			std::ostringstream head;
			head << "Total: " << total_leak << " bytes, " << (static_cast<double>(total_leak) / (double)(1024 * 1024)) << " mbs \n";
			head << leak_stream.str();

			process_t::message_box("Leak detected!", head.str().c_str());
			leak_stream.clear();
			head.clear();
#ifdef BRC_PLATFORM_WINDOWS
			__debugbreak();
#else
			__builtin_trap();
#endif
		}
	}
}

#endif
