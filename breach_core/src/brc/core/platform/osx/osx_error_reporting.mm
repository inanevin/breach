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

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dlfcn.h>
#include <exception>
#include <execinfo.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/time.h>
#include <unistd.h>

#import <Cocoa/Cocoa.h>

namespace brc
{
#define ERROR_REPORTING_LISTENER_ID 0x45525250

	namespace
	{
		std::terminate_handler previous_terminate = nullptr;
		struct sigaction	   previous_sigabrt	  = {};
		struct sigaction	   previous_sigsegv	  = {};
		struct sigaction	   previous_sigbus	  = {};
		struct sigaction	   previous_sigill	  = {};
		struct sigaction	   previous_sigfpe	  = {};
		struct sigaction	   previous_sigtrap	  = {};
		std::atomic<int>	   reporting_crash	  = 0;

		int file_handle_to_fd(void* handle) noexcept
		{
			return static_cast<int>(reinterpret_cast<intptr_t>(handle)) - 1;
		}

		void* fd_to_file_handle(int fd) noexcept
		{
			return reinterpret_cast<void*>(static_cast<intptr_t>(fd) + 1);
		}

		u64 get_current_thread_id() noexcept
		{
			u64 tid = 0;
			pthread_threadid_np(nullptr, &tid);
			return tid;
		}

		const char* signal_name(int sig) noexcept
		{
			switch (sig)
			{
			case SIGABRT:
				return "SIGABRT";
			case SIGSEGV:
				return "SIGSEGV";
			case SIGBUS:
				return "SIGBUS";
			case SIGILL:
				return "SIGILL";
			case SIGFPE:
				return "SIGFPE";
			case SIGTRAP:
				return "SIGTRAP";
			default:
				return "UNKNOWN";
			}
		}

		void report_file_failure(const char* operation, const char* path, int err)
		{
			char message[2048] = {};
			std::snprintf(message, sizeof(message), "Could not %s the error log (errno %d: %s).\n%s", operation, err, std::strerror(err), path);
			std::fprintf(stderr, "%s\n", message);
		}

		bool write_all(int fd, const char* data, size_t size) noexcept
		{
			size_t written_total = 0;

			while (written_total < size)
			{
				const ssize_t written = ::write(fd, data + written_total, size - written_total);

				if (written < 0)
				{
					if (errno == EINTR)
						continue;

					return false;
				}

				written_total += static_cast<size_t>(written);
			}

			return true;
		}

		void crash_signal_handler(int sig, siginfo_t* info, void* context)
		{
			char reason[256] = {};
			std::snprintf(reason, sizeof(reason), "Unhandled signal %s (%d) at 0x%p on thread %llu.", signal_name(sig), sig, info != nullptr ? info->si_addr : nullptr, static_cast<unsigned long long>(get_current_thread_id()));
			error_reporting_t::get().report_crash(reason);
		}
	}

	bool error_reporting_t::init(const char* application)
	{
		BRC_ASSERT(_file == nullptr);

		timeval tv = {};
		gettimeofday(&tv, nullptr);
		std::tm utc = {};
		gmtime_r(&tv.tv_sec, &utc);

		char filename[160] = {};
		std::snprintf(filename, sizeof(filename), "%s-%04d%02d%02d-%02d%02d%02d-%03d-%d.log", application, utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec, static_cast<int>(tv.tv_usec / 1000), static_cast<int>(getpid()));
		_filename = filename;

		if (!set_project_name(application))
			return false;

		reporting_crash.store(0, std::memory_order_relaxed);

		previous_terminate = std::set_terminate([]() {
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

		struct sigaction action = {};
		action.sa_sigaction		= crash_signal_handler;
		action.sa_flags			= SA_SIGINFO | SA_RESETHAND;
		sigemptyset(&action.sa_mask);

		sigaction(SIGABRT, &action, &previous_sigabrt);
		sigaction(SIGSEGV, &action, &previous_sigsegv);
		sigaction(SIGBUS, &action, &previous_sigbus);
		sigaction(SIGILL, &action, &previous_sigill);
		sigaction(SIGFPE, &action, &previous_sigfpe);
		sigaction(SIGTRAP, &action, &previous_sigtrap);

		log_t::get().add_listener(ERROR_REPORTING_LISTENER_ID, on_log, this);
		return true;
	}

	void error_reporting_t::uninit()
	{
		log_t::get().remove_listener(ERROR_REPORTING_LISTENER_ID);

		LOCK_GUARD(_mutex);

		if (!write_line("Session", "Graceful shutdown."))
			report_file_failure("write", _log_path.c_str(), errno);

		close_file();
		std::set_terminate(previous_terminate);
		sigaction(SIGABRT, &previous_sigabrt, nullptr);
		sigaction(SIGSEGV, &previous_sigsegv, nullptr);
		sigaction(SIGBUS, &previous_sigbus, nullptr);
		sigaction(SIGILL, &previous_sigill, nullptr);
		sigaction(SIGFPE, &previous_sigfpe, nullptr);
		sigaction(SIGTRAP, &previous_sigtrap, nullptr);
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

		const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);

		if (fd < 0)
		{
			BRC_ERR("could not open error log {0}: errno {1}", path, errno);
			return false;
		}

		LOCK_GUARD(_mutex);

		if (_file != nullptr)
			close_file();

		_file	   = fd_to_file_handle(fd);
		_log_path  = path;
		_io_failed = false;

		return true;
	}

	void error_reporting_t::close_file()
	{
		if (_file == nullptr)
			return;

		const int fd = file_handle_to_fd(_file);

		if (::fsync(fd) != 0)
			report_file_failure("flush", _log_path.c_str(), errno);

		if (::close(fd) != 0)
			report_file_failure("close", _log_path.c_str(), errno);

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
			report_file_failure("write", reporting._log_path.c_str(), errno);
		}
	}

	bool error_reporting_t::write_line(const char* level, const char* message) noexcept
	{
		if (_file == nullptr)
			return false;

		timeval tv = {};
		gettimeofday(&tv, nullptr);
		std::tm utc = {};
		gmtime_r(&tv.tv_sec, &utc);

		char	  prefix[128] = {};
		const int prefix_size = std::snprintf(prefix,
											  sizeof(prefix),
											  "%04d-%02d-%02d %02d:%02d:%02d.%03d UTC [%llu] [%s] ",
											  utc.tm_year + 1900,
											  utc.tm_mon + 1,
											  utc.tm_mday,
											  utc.tm_hour,
											  utc.tm_min,
											  utc.tm_sec,
											  static_cast<int>(tv.tv_usec / 1000),
											  static_cast<unsigned long long>(get_current_thread_id()),
											  level);

		if (prefix_size <= 0)
			return false;

		const int	 fd			  = file_handle_to_fd(_file);
		const size_t clamped_len  = static_cast<size_t>(prefix_size) < sizeof(prefix) ? static_cast<size_t>(prefix_size) : sizeof(prefix) - 1;
		const size_t message_size = std::strlen(message);

		if (!write_all(fd, prefix, clamped_len))
			return false;

		if (!write_all(fd, message, message_size))
			return false;

		return write_all(fd, "\n", 1);
	}

	void error_reporting_t::set_gpu_info(const char* name, u64 driver_version)
	{
		LOCK_GUARD(_mutex);

		if (driver_version == 0)
			std::snprintf(_gpu_info, sizeof(_gpu_info), "%s", name);
		else
			std::snprintf(_gpu_info, sizeof(_gpu_info), "%s, driver %hu.%hu.%hu.%hu", name, static_cast<u16>(driver_version >> 48), static_cast<u16>(driver_version >> 32), static_cast<u16>(driver_version >> 16), static_cast<u16>(driver_version));
	}

	bool error_reporting_t::write_crash_details(void* context) noexcept
	{
		char text[2048] = {};
		std::snprintf(text, sizeof(text), "Breach %d.%d.%d (%s), build %s", BRC_MAJOR, BRC_MINOR, BRC_PATCH, BRC_CONFIGURATION, BRC_BUILD);
		bool written = write_line("Engine", text);

		@autoreleasepool
		{
			NSString* os_version = [[NSProcessInfo processInfo] operatingSystemVersionString];
			std::snprintf(text, sizeof(text), "macOS %s", os_version != nil ? [os_version UTF8String] : "version unavailable");
			written &= write_line("OS", text);
		}

		written &= write_line("GPU", _gpu_info);
		written &= write_line("Stack", "Call stack (most recent frame first)");

		void*	  frames[64] = {};
		const int count		 = backtrace(frames, 64);

		for (int index = 0; index < count; ++index)
		{
			Dl_info		info	= {};
			const char* mod		= "unknown";
			const char* sym		= nullptr;
			uintptr_t	mod_off = 0;
			uintptr_t	sym_off = 0;

			if (dladdr(frames[index], &info) != 0)
			{
				if (info.dli_fname != nullptr)
				{
					const char* slash = std::strrchr(info.dli_fname, '/');
					mod				  = slash != nullptr ? slash + 1 : info.dli_fname;
				}

				if (info.dli_fbase != nullptr)
					mod_off = reinterpret_cast<uintptr_t>(frames[index]) - reinterpret_cast<uintptr_t>(info.dli_fbase);

				if (info.dli_sname != nullptr)
				{
					sym		= info.dli_sname;
					sym_off = reinterpret_cast<uintptr_t>(frames[index]) - reinterpret_cast<uintptr_t>(info.dli_saddr);
				}
			}

			if (sym != nullptr)
				std::snprintf(
					text, sizeof(text), "#%02d 0x%016llX %s+0x%llX!%s+0x%llX", index, static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(frames[index])), mod, static_cast<unsigned long long>(mod_off), sym, static_cast<unsigned long long>(sym_off));
			else
				std::snprintf(text, sizeof(text), "#%02d 0x%016llX %s+0x%llX", index, static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(frames[index])), mod, static_cast<unsigned long long>(mod_off));

			written &= write_line("Stack", text);
		}

		if (_file != nullptr)
			written &= (::fsync(file_handle_to_fd(_file)) == 0);

		return written;
	}

	[[noreturn]] void error_reporting_t::report_crash(const char* reason) noexcept
	{
		report_crash_impl(reason, nullptr);
	}

	[[noreturn]] void error_reporting_t::report_crash_impl(const char* reason, void* context) noexcept
	{
		int expected = 0;

		if (!reporting_crash.compare_exchange_strong(expected, 1))
			_exit(EXIT_FAILURE);

		char message[4096] = {};
		char path[2048]	   = {};

		if (_mutex.try_lock())
		{
			bool written = write_line("Crash", reason);
			written &= write_crash_details(context);
			const bool flushed = _file != nullptr && ::fsync(file_handle_to_fd(_file)) == 0;
			std::snprintf(path, sizeof(path), "%s", _log_path.c_str());
			std::snprintf(message, sizeof(message), "Breach stopped unexpectedly.\n\n%s\n\nLog: %s%s\n\nShow the log in Finder?", reason, path, written && flushed && !_io_failed ? "" : "\nThe log could not be fully written or flushed.");
			_mutex.unlock();

			if ([NSThread isMainThread] && NSApp != nil)
			{
				@autoreleasepool
				{
					NSAlert* alert = [[NSAlert alloc] init];
					[alert setAlertStyle:NSAlertStyleCritical];
					[alert setMessageText:@"Breach crash"];
					[alert setInformativeText:[NSString stringWithUTF8String:message]];
					[alert addButtonWithTitle:@"Show in Finder"];
					[alert addButtonWithTitle:@"Close"];

					if ([alert runModal] == NSAlertFirstButtonReturn && path[0] != '\0')
					{
						NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];
						[[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[ url ]];
					}
				}
			}
			else
				std::fprintf(stderr, "%s\n", message);
		}
		else
			std::fprintf(stderr, "Breach stopped unexpectedly: %s\n", reason);

		_exit(EXIT_FAILURE);
	}
}
