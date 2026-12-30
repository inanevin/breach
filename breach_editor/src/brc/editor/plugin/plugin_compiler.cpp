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
#include "editor/plugin/plugin_compiler.hpp"

#include <brc/core/data/string_util.hpp>
#include <brc/core/io/assert.hpp>
#include <brc/core/io/file_system.hpp>
#include <brc/core/io/log.hpp>
#include <brc/core/platform/process.hpp>
#include <brc/core/platform/time.hpp>
#include <brc/core/serialization/serialization.hpp>
#include <brc/core/vendor/nhlohmann/json.hpp>

#ifdef BRC_PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#elif defined(BRC_PLATFORM_OSX)
#include <cerrno>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace brc
{
	void from_json(const nlohmann::json& json, plugin_ide_session_t& session)
	{
		session.creation_time = json.value<u64>("creation_time", 0);
		session.process_id	  = json.value<u32>("process_id", 0);
	}

	const char* plugin_compiler_t::get_shared_library_extension()
	{
#ifdef BRC_PLATFORM_OSX
		return ".dylib";
#else
		return ".dll";
#endif
	}

	const char* plugin_compiler_t::get_executable_extension()
	{
#ifdef BRC_PLATFORM_OSX
		return "";
#else
		return ".exe";
#endif
	}

	const char* plugin_compiler_t::get_cmake_relative_path()
	{
#ifdef BRC_PLATFORM_OSX
		return "tools/cmake/bin/cmake";
#else
		return "tools/cmake/bin/cmake.exe";
#endif
	}

	const char* plugin_compiler_t::get_mcp_relative_path()
	{
#ifdef BRC_PLATFORM_OSX
		return "tools/mcp/breach_mcp";
#else
		return "tools/mcp/breach_mcp.exe";
#endif
	}

	const char* plugin_compiler_t::get_ide_name()
	{
#ifdef BRC_PLATFORM_OSX
		return "Xcode";
#else
		return "Visual Studio";
#endif
	}

#ifdef BRC_PLATFORM_WINDOWS
	bool plugin_compiler_t::run_visual_studio(const char* solution_path, const string_t& arguments, string_t& diagnostics)
	{
		const string_t resources_dir = file_system_t::get_resources_directory();

		if (resources_dir.empty())
			return false;

		wchar_t	   system_directory[MAX_PATH] = {};
		const UINT length					  = GetSystemDirectoryW(system_directory, MAX_PATH);

		if (length == 0 || length >= MAX_PATH)
		{
			diagnostics = "Cannot locate Windows PowerShell, Windows error " + std::to_string(GetLastError());
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		const string_t script			 = resources_dir + "assets/packaging/visual_studio/open_project.ps1";
		const string_t absolute_solution = file_system_t::get_absolute_path(solution_path);

		if (!file_system_t::exists(script.c_str()))
		{
			diagnostics = "The SDK is missing Visual Studio automation: " + script;
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		const wstring_t wide_host = wstring_t(system_directory, length) + L"/WindowsPowerShell/v1.0/powershell.exe";
		string_t		host	  = {};
		const int		bytes	  = WideCharToMultiByte(CP_UTF8, 0, wide_host.c_str(), static_cast<int>(wide_host.size()), nullptr, 0, nullptr, nullptr);

		if (bytes == 0)
		{
			diagnostics = "Cannot convert the PowerShell path, Windows error " + std::to_string(GetLastError());
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		host.resize(static_cast<size_t>(bytes));

		if (WideCharToMultiByte(CP_UTF8, 0, wide_host.c_str(), static_cast<int>(wide_host.size()), host.data(), bytes, nullptr, nullptr) == 0)
		{
			diagnostics = "Cannot convert the PowerShell path, Windows error " + std::to_string(GetLastError());
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		const string_t command = "\"" + host + "\" -NoLogo -NoProfile -NonInteractive -STA -ExecutionPolicy Bypass -File \"" + script + "\" -SolutionPath \"" + absolute_solution + "\" " + arguments;

		process_execute_result_t execution = process_t::execute(command.c_str());
		diagnostics						   = std::move(execution.output);
		const string_t log_path			   = file_system_t::get_directory_of_file(absolute_solution.c_str()) + "visual_studio.log";

		if (!serializer_t::write_to_file(log_path.c_str(), diagnostics))
			BRC_ERR("could not save Visual Studio diagnostics to {0}", log_path);

		if (!execution.started || execution.exit_code != 0)
		{
			BRC_ERR("Visual Studio automation failed (exit {0}). Log: {1}\n{2}", execution.exit_code, log_path, diagnostics);
			return false;
		}

		return true;
	}

	bool plugin_compiler_t::open_project(const char* solution_path, plugin_ide_session_t& session, string_t& diagnostics)
	{
		session			  = {};
		const bool opened = run_visual_studio(solution_path, "", diagnostics);
		if (!opened)
			return false;

		const nlohmann::json response = nlohmann::json::parse(diagnostics, nullptr, false);
		if (response.is_discarded())
		{
			diagnostics = "Could not read the Visual Studio session for " + string_t(solution_path);
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		try
		{
			plugin_ide_session_t opened_session = {};
			response.get_to(opened_session);
			if (opened_session.process_id == 0 || opened_session.creation_time == 0)
			{
				diagnostics = "Invalid Visual Studio session for " + string_t(solution_path);
				BRC_ERR("{0}", diagnostics);
				return false;
			}

			session = opened_session;
		}
		catch (const nlohmann::json::exception& error)
		{
			diagnostics = "Invalid Visual Studio session for " + string_t(solution_path) + ": " + error.what();
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		diagnostics = "Opened " + string_t(solution_path) + " in Visual Studio process " + std::to_string(session.process_id);
		BRC_INFO("{0}", diagnostics);
		return true;
	}

	bool plugin_compiler_t::set_debugging(const char* solution_path, const plugin_ide_session_t& session, bool enabled, string_t& diagnostics)
	{
		const bool debugger_present = process_t::is_debugger_present();

		if (!enabled && !debugger_present)
			return true;

		const string_t arguments =
			string_t(enabled ? "-Action Attach" : "-Action Detach") + " -IdeProcessId " + std::to_string(session.process_id) + " -IdeCreationTime " + std::to_string(session.creation_time) + " -TargetProcessId " + std::to_string(process_t::get_process_id());
		const bool succeeded = run_visual_studio(solution_path, arguments, diagnostics);

		if (succeeded)
			BRC_INFO("{0}", diagnostics);

		return succeeded;
	}
#elif defined(BRC_PLATFORM_OSX)
	bool plugin_compiler_t::open_project(const char* solution_path, plugin_ide_session_t& session, string_t& diagnostics)
	{
		session = {};

		const string_t absolute_project = file_system_t::get_absolute_path(solution_path);
		const string_t command			= "open \"" + absolute_project + "\"";

		process_execute_result_t execution = process_t::execute(command.c_str());

		if (!execution.started || execution.exit_code != 0)
		{
			diagnostics = execution.output.empty() ? "Could not open " + absolute_project + " in Xcode" : std::move(execution.output);
			BRC_ERR("failed to open Xcode project {0} (exit {1}): {2}", absolute_project, execution.exit_code, diagnostics);
			return false;
		}

		diagnostics = "Opened " + absolute_project + " in Xcode";
		BRC_INFO("{0}", diagnostics);
		return true;
	}

	bool plugin_compiler_t::set_debugging(const char* solution_path, const plugin_ide_session_t& session, bool enabled, string_t& diagnostics)
	{
		if (!enabled && !process_t::is_debugger_present())
			return true;

		diagnostics = "Automatic debugger attach/detach is not supported on macOS. Open the project in Xcode and use Debug -> Attach to Process -> breach_editor_launcher (PID " + std::to_string(process_t::get_process_id()) + ").";
		BRC_WARN("{0}", diagnostics);
		return false;
	}
#endif

	plugin_compile_result_t plugin_compiler_t::compile(const char* build_directory, const char* output_game_dll, const char* configuration, bool clean)
	{
		plugin_compile_result_t result		  = {};
		const string_t			resources_dir = file_system_t::get_resources_directory();

		if (resources_dir.empty())
			return result;

		const string_t target  = file_system_t::get_filename_from_path(output_game_dll);
		const string_t cmake   = resources_dir + "assets/breach_sdk/" + get_cmake_relative_path();
		string_t	   command = "\"" + cmake + "\" --build \"" + build_directory + "\" --config " + configuration + " --target \"" + target + "\"";

		if (clean)
			command += " --clean-first";

		process_execute_result_t execution = process_t::execute(command.c_str());
		result.exit_code				   = execution.exit_code;
		result.diagnostics				   = std::move(execution.output);
		result.success					   = execution.started && execution.exit_code == 0;

#ifdef BRC_PLATFORM_WINDOWS
		const wstring_t			  output	 = string_util::to_wstr(output_game_dll);
		WIN32_FILE_ATTRIBUTE_DATA attributes = {};

		if (GetFileAttributesExW(output.c_str(), GetFileExInfoStandard, &attributes))
		{
			result.stamp = {
				.write_time = (static_cast<u64>(attributes.ftLastWriteTime.dwHighDateTime) << 32) | attributes.ftLastWriteTime.dwLowDateTime,
				.size		= (static_cast<u64>(attributes.nFileSizeHigh) << 32) | attributes.nFileSizeLow,
			};
		}
		else if (result.success)
		{
			result.success = false;
			result.diagnostics += "\nBuild succeeded but the expected game DLL is missing: ";
			result.diagnostics += output_game_dll;
		}
#elif defined(BRC_PLATFORM_OSX)
		struct stat output_stat = {};

		if (::stat(output_game_dll, &output_stat) == 0 && S_ISREG(output_stat.st_mode))
		{
			result.stamp = {
				.write_time = static_cast<u64>(output_stat.st_mtimespec.tv_sec) * 1'000'000'000ull + static_cast<u64>(output_stat.st_mtimespec.tv_nsec),
				.size		= static_cast<u64>(output_stat.st_size),
			};
		}
		else if (result.success)
		{
			result.success = false;
			result.diagnostics += "\nBuild succeeded but the expected game plugin is missing: ";
			result.diagnostics += output_game_dll;
		}
#endif

		const string_t log_path = string_t(build_directory) + "build.log";

		if (!serializer_t::write_to_file(log_path.c_str(), command + "\n\n" + result.diagnostics))
			BRC_ERR("could not write plugin build diagnostics to {0}", log_path);

		if (!result.success)
			BRC_ERR("C++ project build failed (exit {0}). Log: {1}\n{2}", result.exit_code, log_path, result.diagnostics);

		return result;
	}

	plugin_stage_result_t plugin_compiler_t::stage(const char* output_game_dll, const char* shadow_directory, const plugin_binary_stamp_t& previous_stamp)
	{
		plugin_stage_result_t result = {};

#ifdef BRC_PLATFORM_WINDOWS
		const string_t base		 = file_system_t::remove_extensions_from_path(output_game_dll);
		const string_t sources[] = {output_game_dll, base + ".pdb"};
		HANDLE		   files[]	 = {INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE};

		for (u32 index = 0; index < std::size(files); ++index)
		{
			const wstring_t source = string_util::to_wstr(sources[index]);
			files[index]		   = CreateFileW(source.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

			if (files[index] == INVALID_HANDLE_VALUE)
			{
				const DWORD error = GetLastError();

				if (index == 1 && error == ERROR_FILE_NOT_FOUND)
					continue;

				result.state	   = error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION || error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? plugin_stage_state_e::retry : plugin_stage_state_e::failed;
				result.diagnostics = "Cannot read plugin build file " + sources[index] + ", Windows error " + std::to_string(error);
				break;
			}

			if (index == 0)
			{
				BY_HANDLE_FILE_INFORMATION info = {};

				if (!GetFileInformationByHandle(files[index], &info))
				{
					result.diagnostics = "Cannot inspect " + sources[index] + ", Windows error " + std::to_string(GetLastError());
					break;
				}

				result.stamp = {
					.write_time = (static_cast<u64>(info.ftLastWriteTime.dwHighDateTime) << 32) | info.ftLastWriteTime.dwLowDateTime,
					.size		= (static_cast<u64>(info.nFileSizeHigh) << 32) | info.nFileSizeLow,
				};
			}
		}

		if (result.diagnostics.empty() && result.stamp == previous_stamp)
			result.state = plugin_stage_state_e::unchanged;
		else if (result.diagnostics.empty())
		{
			static u64	   generation = 0;
			const string_t directory  = file_system_t::get_absolute_path(shadow_directory) + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()) + "-" + std::to_string(++generation) + "/";
			bool		   copied	  = file_system_t::ensure_directory(directory.c_str());

			if (!copied)
				result.diagnostics = "Cannot create plugin DLL copy directory: " + directory;

			for (u32 index = 0; copied && index < std::size(files); ++index)
			{
				if (files[index] == INVALID_HANDLE_VALUE)
					continue;

				const string_t	destination		 = directory + file_system_t::get_filename_and_extension_from_path(sources[index]);
				const wstring_t source			 = string_util::to_wstr(sources[index]);
				const wstring_t wide_destination = string_util::to_wstr(destination);
				copied							 = CopyFileW(source.c_str(), wide_destination.c_str(), TRUE) != FALSE;

				if (!copied)
					result.diagnostics = "Cannot copy " + sources[index] + " to " + directory + ", Windows error " + std::to_string(GetLastError());

				if (index == 0)
					result.game_path = destination;
			}

			result.state = copied ? plugin_stage_state_e::ready : plugin_stage_state_e::failed;
		}

		for (HANDLE file : files)
		{
			if (file != INVALID_HANDLE_VALUE)
				CloseHandle(file);
		}
#elif defined(BRC_PLATFORM_OSX)
		struct stat source_stat = {};

		if (::stat(output_game_dll, &source_stat) != 0 || !S_ISREG(source_stat.st_mode))
		{
			const int error	   = errno;
			result.state	   = error == ENOENT || error == EAGAIN || error == EBUSY ? plugin_stage_state_e::retry : plugin_stage_state_e::failed;
			result.diagnostics = "Cannot read plugin build file " + string_t(output_game_dll) + " (errno " + std::to_string(error) + ")";
			return result;
		}

		result.stamp = {
			.write_time = static_cast<u64>(source_stat.st_mtimespec.tv_sec) * 1'000'000'000ull + static_cast<u64>(source_stat.st_mtimespec.tv_nsec),
			.size		= static_cast<u64>(source_stat.st_size),
		};

		if (result.stamp == previous_stamp)
		{
			result.state = plugin_stage_state_e::unchanged;
			return result;
		}

		static u64	   generation = 0;
		const u64	   ticks	  = static_cast<u64>(time_t::get_cpu_microseconds());
		const string_t directory  = file_system_t::get_absolute_path(shadow_directory) + std::to_string(process_t::get_process_id()) + "-" + std::to_string(ticks) + "-" + std::to_string(++generation) + "/";

		if (!file_system_t::ensure_directory(directory.c_str()))
		{
			result.diagnostics = "Cannot create plugin copy directory: " + directory;
			result.state	   = plugin_stage_state_e::failed;
			return result;
		}

		const string_t destination = directory + file_system_t::get_filename_and_extension_from_path(output_game_dll);

		if (!file_system_t::copy_file(output_game_dll, destination.c_str()))
		{
			result.diagnostics = "Cannot copy " + string_t(output_game_dll) + " to " + directory;
			result.state	   = plugin_stage_state_e::failed;
			return result;
		}

		::chmod(destination.c_str(), source_stat.st_mode & 07777);

		const string_t dsym_source = string_t(output_game_dll) + ".dSYM/";

		if (file_system_t::is_directory(dsym_source.c_str()))
		{
			const string_t	   dsym_dest  = destination + ".dSYM/";
			vector_t<string_t> dsym_files = {};
			file_system_t::get_files_recursive(dsym_source.c_str(), dsym_files);

			for (const string_t& src_file : dsym_files)
			{
				const string_t rel		  = file_system_t::get_relative(dsym_source.c_str(), src_file.c_str());
				const string_t dst_file	  = dsym_dest + rel;
				const string_t dst_parent = file_system_t::get_directory_of_file(dst_file.c_str());

				if (!dst_parent.empty())
					file_system_t::ensure_directory(dst_parent.c_str());

				file_system_t::copy_file(src_file.c_str(), dst_file.c_str());
			}
		}

		result.game_path = destination;
		result.state	 = plugin_stage_state_e::ready;
#endif

		return result;
	}
}
