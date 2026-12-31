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

#include "core/platform/process.hpp"
#include "core/data/string_util.hpp"
#include "core/io/assert.hpp"
#include "core/io/file_system.hpp"
#include "core/io/log.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <psapi.h>
#include <cstdio>
#include <shellapi.h>
#include <shobjidl.h>

namespace brc
{
	bool process_t::get_memory_usage_bytes(u64& bytes)
	{
		PROCESS_MEMORY_COUNTERS counters{.cb = sizeof(PROCESS_MEMORY_COUNTERS)};
		const bool				queried = K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)) != FALSE;

		if (!queried)
		{
			BRC_ERR("Failed to query process memory usage: {0}", GetLastError());
			return false;
		}

		bytes = static_cast<u64>(counters.WorkingSetSize);
		return true;
	}

	void* process_t::load_library(const char* path, string_t& diagnostics)
	{
		const wstring_t absolute_path = string_util::to_wstr(file_system_t::get_absolute_path(path));
		const HMODULE	library		  = LoadLibraryExW(absolute_path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);

		if (library == nullptr)
		{
			diagnostics = "Cannot load library " + string_t(path) + ", Windows error " + std::to_string(GetLastError());
			BRC_ERR("{0}", diagnostics);
		}

		return library;
	}

	void* process_t::get_library_symbol(void* library, const char* name, string_t& diagnostics)
	{
		BRC_ASSERT(library != nullptr);

		const FARPROC symbol = GetProcAddress(static_cast<HMODULE>(library), name);

		if (symbol == nullptr)
		{
			diagnostics = "Cannot find library symbol " + string_t(name) + ", Windows error " + std::to_string(GetLastError());
			BRC_ERR("{0}", diagnostics);
		}

		return reinterpret_cast<void*>(symbol);
	}

	bool process_t::unload_library(void* library, string_t& diagnostics)
	{
		BRC_ASSERT(library != nullptr);

		if (!FreeLibrary(static_cast<HMODULE>(library)))
		{
			diagnostics = "Cannot unload library, Windows error " + std::to_string(GetLastError());
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		return true;
	}

	void process_t::open_url(const char* url)
	{
		SHELLEXECUTEINFOA execute_info = {
			.cbSize = sizeof(SHELLEXECUTEINFOA),
			.lpVerb = "open",
			.lpFile = url,
			.nShow	= SW_SHOWNORMAL,
		};

		if (!ShellExecuteExA(&execute_info))
		{
			const DWORD error = GetLastError();

			BRC_ERR("could not open URL: {0}", error);
		}
	}

	void process_t::open_file(const char* path)
	{
		wchar_t	   system_directory[MAX_PATH] = {};
		const UINT system_directory_length	  = GetSystemDirectoryW(system_directory, MAX_PATH);

		if (system_directory_length == 0 || system_directory_length >= MAX_PATH)
		{
			BRC_ERR("could not find the Windows system directory.");
			return;
		}

		wstring_t command_path(system_directory, system_directory_length);
		command_path += L"\\cmd.exe";

		wstring_t command_line = L"\"";
		command_line += command_path;
		command_line += L"\" /D /V:OFF /C start \"\" \"";
		command_line += string_util::to_wstr(path);
		command_line += L"\"";

		STARTUPINFOW startup_info = {};
		startup_info.cb			  = sizeof(STARTUPINFOW);

		PROCESS_INFORMATION process_info = {};
		const BOOL			created		 = CreateProcessW(command_path.c_str(), command_line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &startup_info, &process_info);

		if (!created)
		{
			const DWORD error = GetLastError();

			BRC_ERR("could not open file: {0}", error);
			return;
		}

		CloseHandle(process_info.hThread);
		CloseHandle(process_info.hProcess);
	}

	void process_t::open_file_in_vscode(const char* workspace_path, const char* path)
	{
		const wstring_t workspace_path_wide = string_util::to_wstr(workspace_path);
		const wstring_t path_wide			= string_util::to_wstr(path);
		wstring_t		parameters			= L"--reuse-window \"";
		parameters += workspace_path_wide;
		parameters += L"\" --goto \"";
		parameters += path_wide;
		parameters += L"\"";

		SHELLEXECUTEINFOW execute_info = {
			.cbSize		  = sizeof(SHELLEXECUTEINFOW),
			.lpVerb		  = L"open",
			.lpFile		  = L"Code.exe",
			.lpParameters = parameters.c_str(),
			.lpDirectory  = workspace_path_wide.c_str(),
			.nShow		  = SW_SHOWNORMAL,
		};

		if (!ShellExecuteExW(&execute_info))
		{
			const DWORD error = GetLastError();

			BRC_ERR("could not open file in Visual Studio Code: {0}", error);
		}
	}

	bool process_t::open_directory(const char* dir)
	{
		if (!dir || !*dir)
			return false;

		HINSTANCE r = ShellExecuteA(nullptr, "open", dir, nullptr, nullptr, SW_SHOWNORMAL);

		return (reinterpret_cast<INT_PTR>(r) > 32);
	}

	void process_t::message_box(const char* title, const char* msg)
	{
		MessageBox(nullptr, msg, title, MB_OK | MB_ICONERROR);
	}

	void process_t::select_files(const char* title, const char* extension, vector_t<string_t>& out_files)
	{
		out_files.clear();

		IFileOpenDialog* dialog = nullptr;
		HRESULT			 hr		= CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
		if (FAILED(hr))
			return;

		// Title (UTF-8 -> UTF-16)
		if (title && title[0] != '\0')
		{
			int lenW = MultiByteToWideChar(CP_UTF8, 0, title, -1, nullptr, 0);
			if (lenW > 0)
			{
				std::wstring titleW;
				titleW.resize((size_t)lenW - 1);
				MultiByteToWideChar(CP_UTF8, 0, title, -1, titleW.data(), lenW);
				dialog->SetTitle(titleW.c_str());
			}
		}

		// Options
		DWORD options = 0;
		if (SUCCEEDED(dialog->GetOptions(&options)))
		{
			dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_ALLOWMULTISELECT);
		}

		COMDLG_FILTERSPEC filter[1] = {};
		std::wstring	  extW;
		std::wstring	  patternW;
		std::wstring	  labelW;
		std::wstring	  defaultExtW;

		if (extension && extension[0] != '\0')
		{
			const char* ext = extension;
			if (ext[0] == '.')
				++ext;

			int extLenW = MultiByteToWideChar(CP_UTF8, 0, ext, -1, nullptr, 0);
			if (extLenW > 0)
			{
				extW.resize((size_t)extLenW - 1);
				MultiByteToWideChar(CP_UTF8, 0, ext, -1, extW.data(), extLenW);

				size_t start = 0;
				while (start < extW.size())
				{
					while (start < extW.size() && (extW[start] == L'.' || extW[start] == L';' || extW[start] == L',' || extW[start] == L' '))
						++start;

					size_t end = start;
					while (end < extW.size() && extW[end] != L';' && extW[end] != L',' && extW[end] != L' ')
						++end;

					if (end > start)
					{
						if (!patternW.empty())
							patternW += L';';

						if (extW[start] == L'*')
						{
							patternW.append(extW.c_str() + start, end - start);
						}
						else
						{
							if (defaultExtW.empty())
								defaultExtW = extW.substr(start, end - start);
							patternW += L"*." + extW.substr(start, end - start);
						}
					}

					start = end;
				}

				if (!patternW.empty())
				{
					labelW			  = patternW.find(L';') == std::wstring::npos ? patternW : L"Supported Files";
					filter[0].pszName = labelW.c_str();
					filter[0].pszSpec = patternW.c_str();
					dialog->SetFileTypes(1, filter);
					dialog->SetFileTypeIndex(1);
					if (!defaultExtW.empty())
						dialog->SetDefaultExtension(defaultExtW.c_str());
				}
			}
		}

		hr = dialog->Show(nullptr);
		if (SUCCEEDED(hr))
		{
			IShellItemArray* items = nullptr;
			if (SUCCEEDED(dialog->GetResults(&items)) && items)
			{
				DWORD count = 0;
				if (SUCCEEDED(items->GetCount(&count)))
				{
					out_files.reserve((size_t)count);

					for (DWORD i = 0; i < count; ++i)
					{
						IShellItem* item = nullptr;
						if (SUCCEEDED(items->GetItemAt(i, &item)) && item)
						{
							PWSTR pathW = nullptr;
							if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &pathW)) && pathW)
							{
								// UTF-16 -> UTF-8
								int needed = WideCharToMultiByte(CP_UTF8, 0, pathW, -1, nullptr, 0, nullptr, nullptr);
								if (needed > 0)
								{
									string_t path;
									path.resize((size_t)needed - 1);
									WideCharToMultiByte(CP_UTF8, 0, pathW, -1, path.data(), needed, nullptr, nullptr);
									file_system_t::fix_path(path);
									out_files.push_back(std::move(path));
								}
								CoTaskMemFree(pathW);
							}
							item->Release();
						}
					}
				}
				items->Release();
			}
		}

		dialog->Release();
	}

	string_t process_t::select_folder(const char* title)
	{
		string_t result;

		IFileDialog* dialog = nullptr;
		HRESULT		 hr		= CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));

		if (SUCCEEDED(hr))
		{
			DWORD options;
			if (SUCCEEDED(dialog->GetOptions(&options)))
			{
				dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
			}

			hr = dialog->Show(nullptr);
			if (SUCCEEDED(hr))
			{
				IShellItem* item = nullptr;
				if (SUCCEEDED(dialog->GetResult(&item)))
				{
					PWSTR path = nullptr;
					if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
					{
						char buffer_t[MAX_PATH];
						WideCharToMultiByte(CP_UTF8, 0, path, -1, buffer_t, MAX_PATH, nullptr, nullptr);
						result = buffer_t;
						CoTaskMemFree(path);
					}
					item->Release();
				}
			}
			dialog->Release();
		}

		return result;
	}

	string_t process_t::select_file(const char* title, const char* extension)
	{
		string_t result;

		IFileDialog* dialog = nullptr;
		HRESULT		 hr		= CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
		if (FAILED(hr))
			return result;

		// Title
		if (title && title[0] != '\0')
			dialog->SetTitle(reinterpret_cast<LPCWSTR>(std::wstring(title, title + strlen(title)).c_str())); // see note below

		// Options
		DWORD options = 0;
		if (SUCCEEDED(dialog->GetOptions(&options)))
		{
			// FOS_FORCEFILESYSTEM ensures we get a real filesystem path.
			dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST);
		}

		COMDLG_FILTERSPEC filter[1] = {};
		std::wstring	  extW;
		std::wstring	  patternW;
		std::wstring	  labelW;
		std::wstring	  defaultExtW;

		if (extension && extension[0] != '\0')
		{
			const char* ext = extension;
			if (ext[0] == '.')
				++ext;

			int extLenW = MultiByteToWideChar(CP_UTF8, 0, ext, -1, nullptr, 0);
			if (extLenW > 0)
			{
				extW.resize((size_t)extLenW - 1);
				MultiByteToWideChar(CP_UTF8, 0, ext, -1, extW.data(), extLenW);

				size_t start = 0;
				while (start < extW.size())
				{
					while (start < extW.size() && (extW[start] == L'.' || extW[start] == L';' || extW[start] == L',' || extW[start] == L' '))
						++start;

					size_t end = start;
					while (end < extW.size() && extW[end] != L';' && extW[end] != L',' && extW[end] != L' ')
						++end;

					if (end > start)
					{
						if (!patternW.empty())
							patternW += L';';

						if (extW[start] == L'*')
						{
							patternW.append(extW.c_str() + start, end - start);
						}
						else
						{
							if (defaultExtW.empty())
								defaultExtW = extW.substr(start, end - start);
							patternW += L"*." + extW.substr(start, end - start);
						}
					}

					start = end;
				}

				if (!patternW.empty())
				{
					labelW			  = patternW.find(L';') == std::wstring::npos ? patternW : L"Supported Files";
					filter[0].pszName = labelW.c_str();
					filter[0].pszSpec = patternW.c_str();
					dialog->SetFileTypes(1, filter);
					dialog->SetFileTypeIndex(1);
					if (!defaultExtW.empty())
						dialog->SetDefaultExtension(defaultExtW.c_str());
				}
			}
		}

		hr = dialog->Show(nullptr);
		if (SUCCEEDED(hr))
		{
			IShellItem* item = nullptr;
			if (SUCCEEDED(dialog->GetResult(&item)))
			{
				PWSTR path = nullptr;
				if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
				{
					// UTF-16 -> UTF-8
					int needed = WideCharToMultiByte(CP_UTF8, 0, path, -1, nullptr, 0, nullptr, nullptr);
					if (needed > 0)
					{
						result.resize((size_t)needed - 1);
						WideCharToMultiByte(CP_UTF8, 0, path, -1, result.data(), needed, nullptr, nullptr);
					}
					CoTaskMemFree(path);
				}
				item->Release();
			}
		}

		dialog->Release();
		return result;
	}

	string_t process_t::save_file(const char* title, const char* extension)
	{
		string_t result;

		IFileDialog* dialog = nullptr;
		HRESULT		 hr		= CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
		if (FAILED(hr) || dialog == nullptr)
			return result;

		// Title (UTF-8 -> UTF-16)
		if (title && title[0] != '\0')
		{
			int wlen = MultiByteToWideChar(CP_UTF8, 0, title, -1, nullptr, 0);
			if (wlen > 0)
			{
				std::wstring titleW;
				titleW.resize((size_t)wlen - 1);
				MultiByteToWideChar(CP_UTF8, 0, title, -1, titleW.data(), wlen);
				dialog->SetTitle(titleW.c_str());
			}
		}

		// Options
		DWORD options = 0;
		if (SUCCEEDED(dialog->GetOptions(&options)))
		{
			// FOS_FORCEFILESYSTEM ensures SIGDN_FILESYSPATH returns a real filesystem path.
			// FOS_PATHMUSTEXIST prevents choosing a non-existent folder.
			dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_OVERWRITEPROMPT);
		}

		// Extension filter (expects e.g. "png" or ".png")
		COMDLG_FILTERSPEC filter[1] = {};
		std::wstring	  extW;
		std::wstring	  patternW;
		std::wstring	  labelW;

		if (extension && extension[0] != '\0')
		{
			// normalize to "png" (no dot)
			const char* ext = extension;
			if (ext[0] == '.')
				++ext;

			// UTF-8 -> UTF-16
			int extLenW = MultiByteToWideChar(CP_UTF8, 0, ext, -1, nullptr, 0);
			if (extLenW > 0)
			{
				extW.resize((size_t)extLenW - 1);
				MultiByteToWideChar(CP_UTF8, 0, ext, -1, extW.data(), extLenW);

				labelW	 = L"*." + extW;
				patternW = L"*." + extW;

				filter[0].pszName = labelW.c_str();	  // shown in UI
				filter[0].pszSpec = patternW.c_str(); // actual filter
				dialog->SetFileTypes(1, filter);
				dialog->SetFileTypeIndex(1);
				dialog->SetDefaultExtension(extW.c_str());
			}
		}

		hr = dialog->Show(nullptr);
		if (SUCCEEDED(hr))
		{
			IShellItem* item = nullptr;
			if (SUCCEEDED(dialog->GetResult(&item)) && item != nullptr)
			{
				PWSTR pathW = nullptr;
				if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &pathW)) && pathW != nullptr)
				{
					// UTF-16 -> UTF-8
					int needed = WideCharToMultiByte(CP_UTF8, 0, pathW, -1, nullptr, 0, nullptr, nullptr);
					if (needed > 0)
					{
						result.resize((size_t)needed - 1);
						WideCharToMultiByte(CP_UTF8, 0, pathW, -1, result.data(), needed, nullptr, nullptr);
					}
					CoTaskMemFree(pathW);
				}
				item->Release();
			}
		}

		dialog->Release();
		return result;
	}

	string_t process_t::get_clipboard()
	{
		if (!OpenClipboard(nullptr))
			return string_t();

		HANDLE hData = GetClipboardData(CF_UNICODETEXT);
		if (!hData)
		{
			CloseClipboard();
			return string_t();
		}

		const wchar_t* w = static_cast<const wchar_t*>(GlobalLock(hData));
		if (!w)
		{
			CloseClipboard();
			return string_t();
		}

		const int needed = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
		if (needed <= 0)
		{
			GlobalUnlock(hData);
			CloseClipboard();
			return string_t();
		}

		std::string out;
		out.resize(static_cast<size_t>(needed - 1));
		WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), needed, nullptr, nullptr);

		GlobalUnlock(hData);
		CloseClipboard();

		return string_t(out.c_str());
	}

	void process_t::push_clipboard(const char* cp)
	{
		if (!cp)
			cp = "";

		const int wNeeded = MultiByteToWideChar(CP_UTF8, 0, cp, -1, nullptr, 0);
		if (wNeeded <= 0)
			return;

		HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, static_cast<SIZE_T>(wNeeded) * sizeof(wchar_t));
		if (!hMem)
			return;

		wchar_t* wBuf = static_cast<wchar_t*>(GlobalLock(hMem));
		if (!wBuf)
		{
			GlobalFree(hMem);
			return;
		}

		MultiByteToWideChar(CP_UTF8, 0, cp, -1, wBuf, wNeeded);
		GlobalUnlock(hMem);

		if (!OpenClipboard(nullptr))
		{
			GlobalFree(hMem);
			return;
		}

		if (!EmptyClipboard())
		{
			CloseClipboard();
			GlobalFree(hMem);
			return;
		}

		if (!SetClipboardData(CF_UNICODETEXT, hMem))
		{
			CloseClipboard();
			GlobalFree(hMem);
			return;
		}

		CloseClipboard();
	}

	string_t process_t::get_executable_path()
	{
		wstring_t	path(32768, L'\0');
		const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));

		if (length == 0 || length >= path.size())
		{
			BRC_ERR("could not get executable path, error {0}", GetLastError());
			return {};
		}

		const int bytes = WideCharToMultiByte(CP_UTF8, 0, path.data(), static_cast<int>(length), nullptr, 0, nullptr, nullptr);

		if (bytes == 0)
		{
			BRC_ERR("could not convert executable path to UTF-8, error {0}", GetLastError());
			return {};
		}

		string_t result(static_cast<size_t>(bytes), '\0');

		if (WideCharToMultiByte(CP_UTF8, 0, path.data(), static_cast<int>(length), result.data(), bytes, nullptr, nullptr) == 0)
		{
			BRC_ERR("could not convert executable path to UTF-8, error {0}", GetLastError());
			return {};
		}

		file_system_t::fix_path(result);
		return result;
	}

	process_execute_result_t process_t::execute(const char* command_line)
	{
		process_execute_result_t result = {};
		SECURITY_ATTRIBUTES		 security_attributes{
			.nLength			  = sizeof(SECURITY_ATTRIBUTES),
			.lpSecurityDescriptor = nullptr,
			.bInheritHandle		  = TRUE,
		};
		HANDLE read_pipe  = nullptr;
		HANDLE write_pipe = nullptr;

		if (!CreatePipe(&read_pipe, &write_pipe, &security_attributes, 0))
		{
			result.output = "could not create the child process output pipe.";
			return result;
		}

		if (!SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0))
		{
			result.output = "could not configure the child process output pipe.";
			CloseHandle(read_pipe);
			CloseHandle(write_pipe);
			return result;
		}

		STARTUPINFOW startup_info = {};
		startup_info.cb			  = sizeof(STARTUPINFOW);
		startup_info.dwFlags	  = STARTF_USESTDHANDLES;
		startup_info.hStdOutput	  = write_pipe;
		startup_info.hStdError	  = write_pipe;
		startup_info.hStdInput	  = GetStdHandle(STD_INPUT_HANDLE);

		PROCESS_INFORMATION process_info = {};
		wstring_t			wide_command = string_util::to_wstr(command_line);
		const BOOL			created		 = CreateProcessW(nullptr, wide_command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup_info, &process_info);
		const DWORD			create_error = created ? ERROR_SUCCESS : GetLastError();

		CloseHandle(write_pipe);

		if (!created)
		{
			result.output = "could not start the child process. Windows error: ";
			result.output += std::to_string(create_error);
			CloseHandle(read_pipe);
			return result;
		}

		result.started = true;

		char  output_buffer[4096] = {};
		DWORD bytes_read		  = 0;

		while (ReadFile(read_pipe, output_buffer, sizeof(output_buffer), &bytes_read, nullptr) && bytes_read != 0)
			result.output.append(output_buffer, bytes_read);

		WaitForSingleObject(process_info.hProcess, INFINITE);

		DWORD exit_code = 0;
		if (GetExitCodeProcess(process_info.hProcess, &exit_code))
			result.exit_code = static_cast<i32>(exit_code);

		CloseHandle(read_pipe);
		CloseHandle(process_info.hThread);
		CloseHandle(process_info.hProcess);
		return result;
	}

	bool process_t::is_debugger_present()
	{
		return IsDebuggerPresent() != FALSE;
	}

	u32 process_t::get_process_id()
	{
		return static_cast<u32>(GetCurrentProcessId());
	}
}
