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

#include "core/io/error_reporting.hpp"
#include "core/io/assert.hpp"
#include "core/io/file_system.hpp"
#include "core/io/log.hpp"

#include <csignal>
#include <DbgHelp.h>
#include <ShlObj.h>

#pragma comment(lib, "DbgHelp.lib")

namespace brc
{
#define ERROR_REPORTING_LISTENER_ID 0x45525250

	namespace
	{
		LPTOP_LEVEL_EXCEPTION_FILTER previous_exception_filter = nullptr;
		std::terminate_handler		 previous_terminate		   = nullptr;
		void (*previous_abort)(int signal)					   = nullptr;
		_invalid_parameter_handler previous_invalid_parameter  = nullptr;
		volatile LONG			   reporting_crash			   = 0;

		void report_file_failure(const char* operation, const char* path, DWORD error)
		{
			char message[2048] = {};
			_snprintf_s(message, sizeof(message), _TRUNCATE, "Could not %s the error log (Windows error %lu).\n%s", operation, error, path);
			OutputDebugStringA(message);
			MessageBoxA(nullptr, message, "Breach error reporting", MB_OK | MB_ICONERROR);
		}
	}

	bool error_reporting_t::init(const char* application)
	{
		BRC_ASSERT(_file == nullptr);

		SYSTEMTIME time = {};
		GetSystemTime(&time);

		char filename[160] = {};
		_snprintf_s(filename, sizeof(filename), _TRUNCATE, "%s-%04u%02u%02u-%02u%02u%02u-%03u-%lu.log", application, time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds, GetCurrentProcessId());
		_filename = filename;

		if (!set_project_name(application))
			return false;

		InterlockedExchange(&reporting_crash, 0);
		previous_exception_filter = SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* exception) -> LONG {
			char reason[256] = {};
			_snprintf_s(reason, sizeof(reason), _TRUNCATE, "Unhandled Windows exception 0x%08lX at 0x%p on thread %lu.", exception->ExceptionRecord->ExceptionCode, exception->ExceptionRecord->ExceptionAddress, GetCurrentThreadId());

			error_reporting_t::get().report_crash_impl(reason, exception);
		});
		previous_terminate		  = std::set_terminate([]() {
			const std::exception_ptr exception = std::current_exception();

			if (exception)
			{
				try
				{
					std::rethrow_exception(exception);
				}
				catch (const std::exception& error)
				{
					error_reporting_t::get().report_crash(error.what());
				}
				catch (...)
				{
					error_reporting_t::get().report_crash("Unhandled non-standard C++ exception.");
				}
			}

			error_reporting_t::get().report_crash("C++ termination without an active exception.");
		});
		previous_abort			  = std::signal(SIGABRT, [](int signal) { error_reporting_t::get().report_crash("The application called abort."); });
		previous_invalid_parameter =
			_set_invalid_parameter_handler([](const wchar_t* expression, const wchar_t* function, const wchar_t* file, unsigned int line, uintptr_t reserved) { error_reporting_t::get().report_crash("Invalid parameter passed to the C runtime."); });

		log_t::get().add_listener(ERROR_REPORTING_LISTENER_ID, on_log, this);

		return true;
	}

	void error_reporting_t::uninit()
	{
		log_t::get().remove_listener(ERROR_REPORTING_LISTENER_ID);

		LOCK_GUARD(_mutex);

		if (!write_line("Session", "Graceful shutdown."))
			report_file_failure("write", _log_path.c_str(), GetLastError());

		close_file();
		SetUnhandledExceptionFilter(previous_exception_filter);
		std::set_terminate(previous_terminate);
		std::signal(SIGABRT, previous_abort);
		_set_invalid_parameter_handler(previous_invalid_parameter);
	}

	bool error_reporting_t::set_project_name(const char* project_name)
	{
		string_t directory = file_system_t::get_user_directory();

		if (directory.empty())
		{
			BRC_ERR("could not locate the user directory for error reporting");
			return false;
		}

		file_system_t::fix_path_end_slash(directory);
		directory += "Breach/";
		directory += project_name;
		directory += "/Logs/";

		if (!file_system_t::ensure_directory(directory.c_str()))
			return false;

		const string_t path = directory + _filename;

		if (path == _log_path)
			return true;

		HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

		if (file == INVALID_HANDLE_VALUE)
		{
			BRC_ERR("could not open error log {0}: Windows error {1}", path, GetLastError());
			return false;
		}

		const LARGE_INTEGER offset = {};

		if (!SetFilePointerEx(file, offset, nullptr, FILE_END))
		{
			const DWORD error = GetLastError();

			if (!CloseHandle(file))
				report_file_failure("close", path.c_str(), GetLastError());

			BRC_ERR("could not seek to the end of error log {0}: Windows error {1}", path, error);
			return false;
		}

		LOCK_GUARD(_mutex);

		if (_file != nullptr)
			close_file();

		_file	   = file;
		_log_path  = path;
		_io_failed = false;

		return true;
	}

	void error_reporting_t::close_file()
	{
		if (!FlushFileBuffers(_file))
			report_file_failure("flush", _log_path.c_str(), GetLastError());

		if (!CloseHandle(_file))
			report_file_failure("close", _log_path.c_str(), GetLastError());

		_file = nullptr;
	}

	void error_reporting_t::on_log(log_source_e source, log_level_e level, const char* message, void* user_data)
	{
		if (level != log_level_e::warning && level != log_level_e::error)
			return;

		error_reporting_t& reporting = *static_cast<error_reporting_t*>(user_data);
		LOCK_GUARD(reporting._mutex);

		if (reporting._io_failed)
			return;

		if (!reporting.write_line(level == log_level_e::warning ? "Warn" : "Error", message))
		{
			reporting._io_failed = true;
			report_file_failure("write", reporting._log_path.c_str(), GetLastError());
		}
	}

	bool error_reporting_t::write_line(const char* level, const char* message) noexcept
	{
		SYSTEMTIME time = {};
		GetSystemTime(&time);

		char		prefix[128] = {};
		const int	prefix_size = _snprintf_s(prefix, sizeof(prefix), _TRUNCATE, "%04u-%02u-%02u %02u:%02u:%02u.%03u UTC [%lu] [%s] ", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds, GetCurrentThreadId(), level);
		DWORD		written		= 0;
		const DWORD message_size = static_cast<DWORD>(strlen(message));

		if (!WriteFile(_file, prefix, static_cast<DWORD>(prefix_size), &written, nullptr) || written != static_cast<DWORD>(prefix_size))
			return false;

		if (!WriteFile(_file, message, message_size, &written, nullptr) || written != message_size)
			return false;

		return WriteFile(_file, "\r\n", 2, &written, nullptr) && written == 2;
	}

	void error_reporting_t::set_gpu_info(const char* name, u64 driver_version)
	{
		LOCK_GUARD(_mutex);

		if (driver_version == 0)
			_snprintf_s(_gpu_info, sizeof(_gpu_info), _TRUNCATE, "%s, driver unavailable", name);
		else
			_snprintf_s(_gpu_info, sizeof(_gpu_info), _TRUNCATE, "%s, driver %hu.%hu.%hu.%hu", name, static_cast<u16>(driver_version >> 48), static_cast<u16>(driver_version >> 32), static_cast<u16>(driver_version >> 16), static_cast<u16>(driver_version));
	}

	bool error_reporting_t::write_crash_details(EXCEPTION_POINTERS* exception) noexcept
	{
		char text[2048] = {};
		_snprintf_s(text, sizeof(text), _TRUNCATE, "Breach %d.%d.%d (%s), build %s", BRC_MAJOR, BRC_MINOR, BRC_PATCH, BRC_CONFIGURATION, BRC_BUILD);
		bool written = write_line("Engine", text);

		using get_version_fn = LONG(WINAPI*)(OSVERSIONINFOEXW*);
		const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
		const auto get_version = ntdll ? reinterpret_cast<get_version_fn>(GetProcAddress(ntdll, "RtlGetVersion")) : nullptr;
		OSVERSIONINFOEXW version = {.dwOSVersionInfoSize = sizeof(OSVERSIONINFOEXW)};

		if (get_version && get_version(&version) == 0)
		{
			const bool desktop = version.wProductType == VER_NT_WORKSTATION;

			if (desktop && version.dwMajorVersion == 10 && version.dwMinorVersion == 0)
				_snprintf_s(text, sizeof(text), _TRUNCATE, "Windows %s (10.0.%lu)", version.dwBuildNumber >= 22000 ? "11" : "10", version.dwBuildNumber);
			else
				_snprintf_s(text, sizeof(text), _TRUNCATE, "Windows %lu.%lu, build %lu", version.dwMajorVersion, version.dwMinorVersion, version.dwBuildNumber);

			written &= write_line("OS", text);
		}
		else
			written &= write_line("OS", "Windows version unavailable");

		written &= write_line("GPU", _gpu_info);

		CONTEXT context = {};

		if (exception)
		{
			context = *exception->ContextRecord;
			const EXCEPTION_RECORD& record = *exception->ExceptionRecord;

			if (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record.NumberParameters >= 2)
			{
				const ULONG_PTR operation = record.ExceptionInformation[0];
				const char* access = operation == 0 ? "Read" : (operation == 1 ? "Write" : "Execute");
				_snprintf_s(text, sizeof(text), _TRUNCATE, "%s access violation at 0x%p", access, reinterpret_cast<void*>(record.ExceptionInformation[1]));
				written &= write_line("Fault", text);
			}
		}
		else
		{
			RtlCaptureContext(&context);
			written &= write_line("Exception", "No Windows exception record. Stack captured at report time.");
		}

		written &= write_line("Stack", "Call stack (most recent frame first)");
		written &= FlushFileBuffers(_file) != 0;

		// keep symbol lookup separate from the profiler's DbgHelp session
		HANDLE process = nullptr;
		const HANDLE current = GetCurrentProcess();
		const bool duplicated = DuplicateHandle(current, current, current, &process, 0, FALSE, DUPLICATE_SAME_ACCESS) != 0;
		SymSetOptions(SymGetOptions() | SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
		const bool symbols = duplicated && SymInitialize(process, ".", TRUE);

		STACKFRAME64 frame = {};
		frame.AddrPC = {context.Rip, 0, AddrModeFlat};
		frame.AddrStack = {context.Rsp, 0, AddrModeFlat};
		frame.AddrFrame = {context.Rbp, 0, AddrModeFlat};

		alignas(SYMBOL_INFO) char storage[sizeof(SYMBOL_INFO) + MAX_SYM_NAME] = {};
		SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(storage);
		symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
		symbol->MaxNameLen = MAX_SYM_NAME;

		for (u32 index = 0; index < 64; ++index)
		{
			const DWORD64 initial_address = frame.AddrPC.Offset;
			const bool walked = StackWalk64(IMAGE_FILE_MACHINE_AMD64, duplicated ? process : current, GetCurrentThread(), &frame, &context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr) != 0;

			if (!walked && index != 0)
				break;

			const DWORD64 address = walked ? frame.AddrPC.Offset : initial_address;

			if (address == 0)
				break;

			HMODULE module = nullptr;
			char path[MAX_PATH] = {};
			const char* name = "unknown";
			const bool found = GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(address), &module) != 0;

			if (found && GetModuleFileNameA(module, path, MAX_PATH))
			{
				const char* slash = strrchr(path, '\\');
				name = slash ? slash + 1 : path;
			}

			const DWORD64 offset = address - reinterpret_cast<DWORD64>(module);
			DWORD64 displacement = 0;
			DWORD line_displacement = 0;
			IMAGEHLP_LINE64 line = {.SizeOfStruct = sizeof(IMAGEHLP_LINE64)};
			const bool resolved = symbols && SymFromAddr(process, address, &displacement, symbol);
			const bool has_line = symbols && SymGetLineFromAddr64(process, address, &line_displacement, &line);
			char location[768] = {};

			if (has_line)
				_snprintf_s(location, sizeof(location), _TRUNCATE, " (%s:%lu)", line.FileName, line.LineNumber);

			if (resolved)
				_snprintf_s(text, sizeof(text), _TRUNCATE, "#%02u 0x%016llX %s+0x%llX!%s+0x%llX%s", index, address, name, offset, symbol->Name, displacement, location);
			else
				_snprintf_s(text, sizeof(text), _TRUNCATE, "#%02u 0x%016llX %s+0x%llX%s", index, address, name, offset, location);

			written &= write_line("Stack", text);

			if (!walked)
				break;
		}

		if (symbols && !SymCleanup(process))
			OutputDebugStringA("Failed to release crash report symbols.");

		if (duplicated && !CloseHandle(process))
			OutputDebugStringA("Failed to close crash report process handle.");

		return written;
	}

	[[noreturn]] void error_reporting_t::report_crash(const char* reason) noexcept
	{
		report_crash_impl(reason, nullptr);
	}

	[[noreturn]] void error_reporting_t::report_crash_impl(const char* reason, EXCEPTION_POINTERS* exception) noexcept
	{
		if (InterlockedCompareExchange(&reporting_crash, 1, 0) != 0)
		{
			TerminateProcess(GetCurrentProcess(), EXIT_FAILURE);
			std::_Exit(EXIT_FAILURE);
		}

		char message[4096] = {};

		if (_mutex.try_lock())
		{
			bool written = write_line("Crash", reason);
			written &= write_crash_details(exception);
			const bool flushed = FlushFileBuffers(_file) != 0;
			char path[2048] = {};
			strncpy_s(path, _log_path.c_str(), _TRUNCATE);
			_snprintf_s(message, sizeof(message), _TRUNCATE, "Breach stopped unexpectedly.\n\n%s\n\nLog: %s%s\n\nShow the log in File Explorer?", reason, path, written && flushed && !_io_failed ? "" : "\nThe log could not be fully written or flushed.");
			_mutex.unlock();

			if (MessageBoxA(nullptr, message, "Breach crash", MB_YESNO | MB_ICONERROR | MB_TASKMODAL) == IDYES)
			{
				std::replace(path, path + strlen(path), '/', '\\');
				const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
				PIDLIST_ABSOLUTE item = ILCreateFromPathA(path);
				const HRESULT result = item ? SHOpenFolderAndSelectItems(item, 0, nullptr, 0) : E_FAIL;
				CoTaskMemFree(item);

				if (SUCCEEDED(initialized))
					CoUninitialize();

				if (FAILED(result))
				{
					_snprintf_s(message, sizeof(message), _TRUNCATE, "Could not select the crash log in File Explorer.\n\n%s", path);
					MessageBoxA(nullptr, message, "Breach crash", MB_OK | MB_ICONERROR | MB_TASKMODAL);
				}
			}
		}
		else
		{
			_snprintf_s(message, sizeof(message), _TRUNCATE, "Breach stopped unexpectedly.\n\n%s\n\nLogging was active when the crash occurred. Completed records are in the project's Logs folder under AppData/Breach.", reason);
			MessageBoxA(nullptr, message, "Breach crash", MB_OK | MB_ICONERROR | MB_TASKMODAL);
		}

		TerminateProcess(GetCurrentProcess(), EXIT_FAILURE);
		std::_Exit(EXIT_FAILURE);
	}
}
