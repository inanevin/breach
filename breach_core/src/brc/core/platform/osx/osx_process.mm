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
#include "core/io/file_system.hpp"
#include "core/io/log.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <spawn.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <unistd.h>

#import <Cocoa/Cocoa.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

extern char** environ;

namespace
{
	NSArray<UTType*>* build_uttypes_from_extension(const char* extension)
	{
		if (extension == nullptr || extension[0] == '\0')
			return nil;

		NSMutableArray<UTType*>* types = [NSMutableArray array];
		brc::string_t			 raw   = extension;
		size_t					 start = 0;

		while (start <= raw.size())
		{
			size_t end = raw.find_first_of(",; ", start);

			if (end == brc::string_t::npos)
				end = raw.size();

			brc::string_t token = raw.substr(start, end - start);

			while (!token.empty() && (token.front() == '.' || token.front() == '*'))
				token.erase(token.begin());

			if (!token.empty())
			{
				NSString* ext_str = [NSString stringWithUTF8String:token.c_str()];
				UTType*	  ut	  = [UTType typeWithFilenameExtension:ext_str];

				if (ut != nil)
					[types addObject:ut];
			}

			if (end == raw.size())
				break;

			start = end + 1;
		}

		return [types count] > 0 ? types : nil;
	}
}

namespace brc
{
	void* process_t::load_library(const char* path, string_t& diagnostics)
	{
		diagnostics.resize(0);
		dlerror();
		void* handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);

		if (handle == nullptr)
		{
			const char* err = dlerror();
			diagnostics		= string_t("Failed to load library ") + path + ": " + (err != nullptr ? err : "unknown dlopen error");
			BRC_ERR("{0}", diagnostics);
			return nullptr;
		}

		return handle;
	}

	void* process_t::get_library_symbol(void* library, const char* name, string_t& diagnostics)
	{
		diagnostics.resize(0);

		if (library == nullptr)
		{
			diagnostics = string_t("Cannot resolve symbol ") + name + " from null library handle";
			BRC_ERR("{0}", diagnostics);
			return nullptr;
		}

		dlerror();
		void* symbol = dlsym(library, name);

		if (symbol == nullptr)
		{
			const char* err = dlerror();
			diagnostics		= string_t("Failed to resolve symbol ") + name + ": " + (err != nullptr ? err : "symbol not found");
			BRC_ERR("{0}", diagnostics);
			return nullptr;
		}

		return symbol;
	}

	bool process_t::unload_library(void* library, string_t& diagnostics)
	{
		diagnostics.resize(0);

		if (library == nullptr)
			return true;

		dlerror();

		if (dlclose(library) != 0)
		{
			const char* err = dlerror();
			diagnostics		= string_t("Failed to unload library: ") + (err != nullptr ? err : "unknown dlclose error");
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		return true;
	}

	void process_t::open_url(const char* url)
	{
		if (url == nullptr || url[0] == '\0')
			return;

		@autoreleasepool
		{
			NSURL* ns_url = [NSURL URLWithString:[NSString stringWithUTF8String:url]];

			if (ns_url != nil)
				[[NSWorkspace sharedWorkspace] openURL:ns_url];
		}
	}

	void process_t::open_file(const char* path)
	{
		if (path == nullptr || path[0] == '\0')
			return;

		@autoreleasepool
		{
			NSURL* ns_url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];

			if (ns_url != nil)
				[[NSWorkspace sharedWorkspace] openURL:ns_url];
		}
	}

	void process_t::open_file_in_vscode(const char* workspace_path, const char* path)
	{
		const char* candidates[] = {
			"/usr/local/bin/code",
			"/opt/homebrew/bin/code",
			"/Applications/Visual Studio Code.app/Contents/Resources/app/bin/code",
		};

		const char* code_bin = nullptr;

		for (const char* candidate : candidates)
		{
			if (file_system_t::exists(candidate))
			{
				code_bin = candidate;
				break;
			}
		}

		if (code_bin == nullptr)
		{
			open_file(path);
			return;
		}

		string_t command = string_t("\"") + code_bin + "\" --reuse-window";

		if (workspace_path != nullptr && workspace_path[0] != '\0')
			command += string_t(" \"") + workspace_path + "\"";

		if (path != nullptr && path[0] != '\0')
			command += string_t(" --goto \"") + path + "\"";

		execute(command.c_str());
	}

	bool process_t::open_directory(const char* dir)
	{
		if (dir == nullptr || dir[0] == '\0')
			return false;

		@autoreleasepool
		{
			NSURL* ns_url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:dir]];

			if (ns_url == nil)
				return false;

			return [[NSWorkspace sharedWorkspace] openURL:ns_url] != NO;
		}
	}

	namespace
	{
		size_t clamp_utf8_boundary(const string_t& str, size_t max_bytes)
		{
			if (str.size() <= max_bytes)
				return str.size();

			size_t cut = max_bytes;

			while (cut > 0 && (static_cast<u8>(str[cut]) & 0xC0u) == 0x80u)
				--cut;

			return cut;
		}

		NSString* make_nsstring_safe(const char* data, size_t len)
		{
			if (data == nullptr || len == 0)
				return @"";

			NSString* str = [[NSString alloc] initWithBytes:data length:len encoding:NSUTF8StringEncoding];

			if (str == nil)
				str = [[NSString alloc] initWithBytes:data length:len encoding:NSISOLatin1StringEncoding];

			return str != nil ? str : @"";
		}
	}

	void process_t::message_box(const char* title, const char* msg)
	{
		constexpr size_t INLINE_MAX_BYTES  = 1024;
		constexpr size_t INLINE_MAX_LINES  = 16;
		constexpr size_t SUMMARY_MAX_BYTES = 256;
		constexpr size_t SCROLL_MAX_BYTES  = 64 * 1024;

		const string_t safe_title = title != nullptr ? title : "Breach";
		const string_t safe_msg	  = msg != nullptr ? msg : "";

		size_t line_count = 1;

		for (size_t i = 0; i < safe_msg.size() && line_count <= INLINE_MAX_LINES; ++i)
		{
			if (safe_msg[i] == '\n')
				++line_count;
		}

		const bool use_scroll_view = safe_msg.size() > INLINE_MAX_BYTES || line_count > INLINE_MAX_LINES;

		void (^show_alert)(void) = ^{
		  @autoreleasepool
		  {
			  NSAlert* alert = [[NSAlert alloc] init];
			  [alert setAlertStyle:NSAlertStyleInformational];
			  [alert setMessageText:make_nsstring_safe(safe_title.data(), safe_title.size())];

			  if (!use_scroll_view)
			  {
				  [alert setInformativeText:make_nsstring_safe(safe_msg.data(), safe_msg.size())];
			  }
			  else
			  {
				  const size_t first_nl	   = safe_msg.find('\n');
				  const size_t summary_end = first_nl != string_t::npos ? std::min(first_nl, SUMMARY_MAX_BYTES) : std::min(safe_msg.size(), SUMMARY_MAX_BYTES);
				  const size_t summary_len = clamp_utf8_boundary(safe_msg, summary_end);

				  if (summary_len > 0)
					  [alert setInformativeText:make_nsstring_safe(safe_msg.data(), summary_len)];
				  else
					  [alert setInformativeText:@"See details below."];

				  string_t display_msg;

				  if (safe_msg.size() > SCROLL_MAX_BYTES)
				  {
					  const size_t cut = clamp_utf8_boundary(safe_msg, SCROLL_MAX_BYTES);
					  display_msg.assign(safe_msg.data(), cut);
					  display_msg += "\n\n... (truncated)";
				  }
				  else
					  display_msg = safe_msg;

				  NSScrollView* scroll_view = [[NSScrollView alloc] initWithFrame:NSMakeRect(0.0, 0.0, 620.0, 360.0)];
				  [scroll_view setHasVerticalScroller:YES];
				  [scroll_view setHasHorizontalScroller:NO];
				  [scroll_view setAutohidesScrollers:NO];
				  [scroll_view setBorderType:NSBezelBorder];

				  const NSSize content_size = [scroll_view contentSize];
				  NSTextView*  text_view	= [[NSTextView alloc] initWithFrame:NSMakeRect(0.0, 0.0, content_size.width, content_size.height)];
				  [text_view setEditable:NO];
				  [text_view setSelectable:YES];
				  [text_view setDrawsBackground:YES];
				  [text_view setFont:[NSFont monospacedSystemFontOfSize:11.0 weight:NSFontWeightRegular]];
				  [text_view setHorizontallyResizable:NO];
				  [text_view setVerticallyResizable:YES];
				  [text_view setAutoresizingMask:NSViewWidthSizable];
				  [[text_view textContainer] setContainerSize:NSMakeSize(content_size.width, CGFLOAT_MAX)];
				  [[text_view textContainer] setWidthTracksTextView:YES];
				  [text_view setString:make_nsstring_safe(display_msg.data(), display_msg.size())];

				  [scroll_view setDocumentView:text_view];
				  [alert setAccessoryView:scroll_view];
			  }

			  [alert addButtonWithTitle:@"OK"];
			  [alert runModal];
		  }
		};

		if ([NSThread isMainThread])
			show_alert();
		else
			dispatch_sync(dispatch_get_main_queue(), show_alert);
	}

	void process_t::select_files(const char* title, const char* extension, vector_t<string_t>& out_files)
	{
		@autoreleasepool
		{
			NSOpenPanel* panel = [NSOpenPanel openPanel];
			[panel setCanChooseFiles:YES];
			[panel setCanChooseDirectories:NO];
			[panel setAllowsMultipleSelection:YES];

			if (title != nullptr && title[0] != '\0')
				[panel setTitle:[NSString stringWithUTF8String:title]];

			NSArray<UTType*>* types = build_uttypes_from_extension(extension);

			if (types != nil)
				[panel setAllowedContentTypes:types];

			if ([panel runModal] == NSModalResponseOK)
			{
				for (NSURL* url in [panel URLs])
				{
					if (url.path != nil)
					{
						string_t path = [url.path UTF8String];
						file_system_t::fix_path(path);
						out_files.push_back(std::move(path));
					}
				}
			}
		}
	}

	string_t process_t::select_folder(const char* title)
	{
		string_t result = {};

		@autoreleasepool
		{
			NSOpenPanel* panel = [NSOpenPanel openPanel];
			[panel setCanChooseFiles:NO];
			[panel setCanChooseDirectories:YES];
			[panel setAllowsMultipleSelection:NO];

			if (title != nullptr && title[0] != '\0')
				[panel setTitle:[NSString stringWithUTF8String:title]];

			if ([panel runModal] == NSModalResponseOK && [panel URL].path != nil)
			{
				result = [[panel URL].path UTF8String];
				file_system_t::fix_path(result);
			}
		}

		return result;
	}

	string_t process_t::select_file(const char* title, const char* extension)
	{
		string_t result = {};

		@autoreleasepool
		{
			NSOpenPanel* panel = [NSOpenPanel openPanel];
			[panel setCanChooseFiles:YES];
			[panel setCanChooseDirectories:NO];
			[panel setAllowsMultipleSelection:NO];

			if (title != nullptr && title[0] != '\0')
				[panel setTitle:[NSString stringWithUTF8String:title]];

			NSArray<UTType*>* types = build_uttypes_from_extension(extension);

			if (types != nil)
				[panel setAllowedContentTypes:types];

			if ([panel runModal] == NSModalResponseOK && [panel URL].path != nil)
			{
				result = [[panel URL].path UTF8String];
				file_system_t::fix_path(result);
			}
		}

		return result;
	}

	string_t process_t::save_file(const char* title, const char* extension)
	{
		string_t result = {};

		@autoreleasepool
		{
			NSSavePanel* panel = [NSSavePanel savePanel];

			if (title != nullptr && title[0] != '\0')
				[panel setTitle:[NSString stringWithUTF8String:title]];

			NSArray<UTType*>* types = build_uttypes_from_extension(extension);

			if (types != nil)
				[panel setAllowedContentTypes:types];

			if ([panel runModal] == NSModalResponseOK && [panel URL].path != nil)
			{
				result = [[panel URL].path UTF8String];
				file_system_t::fix_path(result);
			}
		}

		return result;
	}

	void process_t::push_clipboard(const char* cp)
	{
		if (cp == nullptr)
			return;

		@autoreleasepool
		{
			NSPasteboard* pasteboard = [NSPasteboard generalPasteboard];
			[pasteboard clearContents];
			[pasteboard setString:[NSString stringWithUTF8String:cp] forType:NSPasteboardTypeString];
		}
	}

	string_t process_t::get_clipboard()
	{
		string_t result = {};

		@autoreleasepool
		{
			NSPasteboard* pasteboard = [NSPasteboard generalPasteboard];
			NSString*	  str		 = [pasteboard stringForType:NSPasteboardTypeString];

			if (str != nil)
				result = [str UTF8String];
		}

		return result;
	}

	string_t process_t::get_executable_path()
	{
		u32 size = 0;
		_NSGetExecutablePath(nullptr, &size);

		if (size == 0)
			return {};

		string_t raw(size, '\0');

		if (_NSGetExecutablePath(raw.data(), &size) != 0)
			return {};

		char resolved[PATH_MAX] = {};

		if (realpath(raw.c_str(), resolved) != nullptr)
		{
			string_t result = resolved;
			file_system_t::fix_path(result);
			return result;
		}

		string_t fallback = raw.c_str();
		file_system_t::fix_path(fallback);
		return fallback;
	}

	process_execute_result_t process_t::execute(const char* command_line)
	{
		process_execute_result_t result = {};

		if (command_line == nullptr || command_line[0] == '\0')
			return result;

		int pipe_fds[2] = {-1, -1};

		if (pipe(pipe_fds) != 0)
		{
			result.output = string_t("could not create child process pipe: ") + std::strerror(errno);
			return result;
		}

		posix_spawn_file_actions_t actions = {};
		posix_spawn_file_actions_init(&actions);
		posix_spawn_file_actions_addclose(&actions, pipe_fds[0]);
		posix_spawn_file_actions_adddup2(&actions, pipe_fds[1], STDOUT_FILENO);
		posix_spawn_file_actions_adddup2(&actions, pipe_fds[1], STDERR_FILENO);
		posix_spawn_file_actions_addclose(&actions, pipe_fds[1]);

		char* const argv[] = {
			const_cast<char*>("/bin/sh"),
			const_cast<char*>("-c"),
			const_cast<char*>(command_line),
			nullptr,
		};

		pid_t	  pid		= 0;
		const int spawn_err = posix_spawn(&pid, "/bin/sh", &actions, nullptr, argv, environ);
		posix_spawn_file_actions_destroy(&actions);
		close(pipe_fds[1]);

		if (spawn_err != 0)
		{
			close(pipe_fds[0]);
			result.output = string_t("could not start child process: ") + std::strerror(spawn_err);
			return result;
		}

		result.started = true;

		char	buffer[4096] = {};
		ssize_t bytes_read	 = 0;

		for (;;)
		{
			bytes_read = read(pipe_fds[0], buffer, sizeof(buffer));

			if (bytes_read > 0)
				result.output.append(buffer, static_cast<size_t>(bytes_read));
			else if (bytes_read == 0)
				break;
			else if (errno != EINTR)
				break;
		}

		close(pipe_fds[0]);

		int status = 0;

		while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		{
		}

		if (WIFEXITED(status))
			result.exit_code = WEXITSTATUS(status);
		else if (WIFSIGNALED(status))
			result.exit_code = 128 + WTERMSIG(status);

		return result;
	}

	bool process_t::is_debugger_present()
	{
		int				  mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
		struct kinfo_proc info	 = {};
		size_t			  size	 = sizeof(info);

		if (sysctl(mib, 4, &info, &size, nullptr, 0) != 0)
			return false;

		return (info.kp_proc.p_flag & P_TRACED) != 0;
	}

	u32 process_t::get_process_id()
	{
		return static_cast<u32>(getpid());
	}

	bool process_t::get_memory_usage_bytes(u64& bytes)
	{
		mach_task_basic_info_data_t info  = {};
		mach_msg_type_number_t		count = MACH_TASK_BASIC_INFO_COUNT;

		if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) != KERN_SUCCESS)
		{
			bytes = 0;
			return false;
		}

		bytes = static_cast<u64>(info.resident_size);
		return true;
	}

}
