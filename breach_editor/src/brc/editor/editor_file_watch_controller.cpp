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

#include "editor/editor_file_watch_controller.hpp"

#include <brc/core/common/hashing.hpp>
#include <brc/core/data/string_view.hpp>
#include <brc/core/data/string_util.hpp>
#include <brc/core/io/assert.hpp>
#include <brc/core/io/file_system.hpp>
#include <brc/core/io/log.hpp>
#include <brc/core/memory/memory.hpp>
#include <brc/core/platform/time.hpp>
#include <brc/core/runtime/engine/engine_threads.hpp>
#include <tracy/Tracy.hpp>

#include <cctype>
#include <cstring>

#ifdef BRC_PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#elif defined(BRC_PLATFORM_OSX)
#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>
#endif

namespace brc
{
#define EDITOR_FILE_CHANGE_DEBOUNCE_US		200000
#define EDITOR_FILE_CHANGE_MAX_PER_TICK		256
#define EDITOR_FILE_RAW_CHANGE_MAX_PER_TICK 4096
#define EDITOR_FILE_WATCH_BUFFER_SIZE		(64 * 1024)
#define EDITOR_FILE_WATCH_PATH_CAPACITY		2048

	namespace
	{
		bool is_temporary_asset_file(string_view_t path)
		{
			constexpr string_view_t prefix	  = ".brc_asset.";
			constexpr string_view_t extension = ".tmp";

			if (!path.ends_with(extension))
				return false;

			const size_t suffix = path.rfind(prefix);

			if (suffix == string_view_t::npos)
				return false;

			const size_t start = suffix + prefix.size();
			const size_t end   = path.size() - extension.size();
			return start < end && path.find_first_not_of("0123456789", start) == end;
		}
	}

#ifdef BRC_PLATFORM_WINDOWS
	struct editor_file_watch_platform_state_t
	{
		struct watch_t
		{
			OVERLAPPED overlapped									= {};
			HANDLE	   handle										= INVALID_HANDLE_VALUE;
			alignas(void*) u8 buffer[EDITOR_FILE_WATCH_BUFFER_SIZE] = {};
		};

		watch_t watches[static_cast<u8>(editor_file_watch_root_e::count)] = {};
		HANDLE	completion_port											  = nullptr;
	};

	namespace
	{
		bool request_file_notifications(editor_file_watch_platform_state_t::watch_t& watch)
		{
			watch.overlapped = {};

			return ReadDirectoryChangesW(watch.handle,
										 watch.buffer,
										 EDITOR_FILE_WATCH_BUFFER_SIZE,
										 TRUE,
										 FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_CREATION | FILE_NOTIFY_CHANGE_SIZE,
										 nullptr,
										 &watch.overlapped,
										 nullptr) != FALSE;
		}
	}
#elif defined(BRC_PLATFORM_OSX)
	struct editor_file_watch_platform_state_t
	{
		struct stream_context_t
		{
			editor_file_watch_controller_t* owner			  = nullptr;
			string_t						canonical_root	  = {};
			sid_t							previous_asset_id = NULL_SID;
			u8								root_index		  = 0;
		};

		stream_context_t contexts[static_cast<u8>(editor_file_watch_root_e::count)] = {};
		FSEventStreamRef streams[static_cast<u8>(editor_file_watch_root_e::count)]	= {};
		dispatch_queue_t queue														= nullptr;

		static void on_fsevents_callback(ConstFSEventStreamRef stream_ref, void* client_callback_info, size_t num_events, void* event_paths, const FSEventStreamEventFlags event_flags[], const FSEventStreamEventId event_ids[])
		{
			auto* ctx = static_cast<stream_context_t*>(client_callback_info);

			if (ctx == nullptr || ctx->owner == nullptr)
				return;

			ctx->owner->on_osx_fsevents(ctx->root_index, num_events, static_cast<const char* const*>(event_paths), event_flags);
		}
	};

	namespace
	{
		void flush_dispatch_queue_noop(void* context)
		{
		}

		string_t resolve_canonical_root(const string_t& path)
		{
			char resolved[PATH_MAX] = {};

			string_t out = realpath(path.c_str(), resolved) != nullptr ? string_t(resolved) : path;

			while (out.size() > 1 && out.back() == '/')
				out.pop_back();

			return out;
		}
	}
#else
	struct editor_file_watch_platform_state_t
	{
	};
#endif

	bool editor_file_watch_controller_t::init(const char* assets_path, const char* cache_path, const char* library_path)
	{
		BRC_ASSERT(is_main_thread());
		BRC_ASSERT(_platform_state == nullptr);

#if !defined(BRC_PLATFORM_WINDOWS) && !defined(BRC_PLATFORM_OSX)
		BRC_ERR("native editor file watching is not implemented on this platform");
		return false;
#else
		_root_paths[static_cast<u8>(editor_file_watch_root_e::assets)] = file_system_t::get_absolute_path(assets_path);
		_root_paths[static_cast<u8>(editor_file_watch_root_e::cache)]  = file_system_t::get_absolute_path(cache_path);
		_root_paths[static_cast<u8>(editor_file_watch_root_e::plugin)] = file_system_t::get_absolute_path(library_path);

		for (u8 i = 0; i < static_cast<u8>(editor_file_watch_root_e::count); ++i)
		{
			string_t normalized_root_path = _root_paths[i];
			string_util::to_lower(normalized_root_path);
			_root_path_hash_seeds[i] = hashing_t::hash_u64(normalized_root_path.c_str(), normalized_root_path.size());
		}

		_platform_state = new editor_file_watch_platform_state_t();

#ifdef BRC_PLATFORM_WINDOWS
		_platform_state->completion_port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 1);

		if (_platform_state->completion_port == nullptr)
		{
			BRC_ERR("failed to create file watch completion port, error {0}", GetLastError());
			delete _platform_state;
			_platform_state = nullptr;
			return false;
		}

		for (u8 i = 0; i < static_cast<u8>(editor_file_watch_root_e::count); ++i)
		{
			editor_file_watch_platform_state_t::watch_t& watch	   = _platform_state->watches[i];
			const wstring_t								 wide_path = string_util::to_wstr(_root_paths[i]);
			watch.handle = CreateFileW(wide_path.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);

			if (watch.handle == INVALID_HANDLE_VALUE)
			{
				BRC_ERR("failed to open file watch directory {0}, error {1}", _root_paths[i], GetLastError());

				for (u8 close_i = 0; close_i < i; ++close_i)
					CloseHandle(_platform_state->watches[close_i].handle);

				CloseHandle(_platform_state->completion_port);
				delete _platform_state;
				_platform_state = nullptr;
				return false;
			}

			const HANDLE completion_port = CreateIoCompletionPort(watch.handle, _platform_state->completion_port, static_cast<ULONG_PTR>(i + 1), 0);

			if (completion_port == nullptr || !request_file_notifications(watch))
			{
				BRC_ERR("failed to start watching directory {0}, error {1}", _root_paths[i], GetLastError());

				for (u8 close_i = 0; close_i <= i; ++close_i)
					CloseHandle(_platform_state->watches[close_i].handle);

				CloseHandle(_platform_state->completion_port);
				delete _platform_state;
				_platform_state = nullptr;
				return false;
			}
		}

		_pending_changes.clear();
		_pending_changes.reserve(4096);
		_changes.resize(0);
		_changes.reserve(EDITOR_FILE_CHANGE_MAX_PER_TICK);
		_stop_requested.store(false, std::memory_order_relaxed);
		_worker_thread = std::thread(&editor_file_watch_controller_t::worker_loop, this);
		return true;
#elif defined(BRC_PLATFORM_OSX)
		_platform_state->queue = dispatch_queue_create("com.inanevin.breach.editor.filewatch", DISPATCH_QUEUE_SERIAL);

		if (_platform_state->queue == nullptr)
		{
			BRC_ERR("failed to create FSEvents dispatch queue");
			delete _platform_state;
			_platform_state = nullptr;
			return false;
		}

		_pending_changes.clear();
		_pending_changes.reserve(4096);
		_changes.resize(0);
		_changes.reserve(EDITOR_FILE_CHANGE_MAX_PER_TICK);
		_stop_requested.store(false, std::memory_order_relaxed);

		for (u8 i = 0; i < static_cast<u8>(editor_file_watch_root_e::count); ++i)
		{
			editor_file_watch_platform_state_t::stream_context_t& ctx = _platform_state->contexts[i];
			ctx.owner												  = this;
			ctx.canonical_root										  = resolve_canonical_root(_root_paths[i]);
			ctx.previous_asset_id									  = NULL_SID;
			ctx.root_index											  = i;

			CFStringRef cf_path = CFStringCreateWithCString(kCFAllocatorDefault, ctx.canonical_root.c_str(), kCFStringEncodingUTF8);

			if (cf_path == nullptr)
			{
				BRC_ERR("failed to create CFString for file watch directory {0}", ctx.canonical_root);

				for (u8 close_i = 0; close_i < i; ++close_i)
				{
					FSEventStreamStop(_platform_state->streams[close_i]);
					FSEventStreamInvalidate(_platform_state->streams[close_i]);
					FSEventStreamRelease(_platform_state->streams[close_i]);
				}

				dispatch_release(_platform_state->queue);
				delete _platform_state;
				_platform_state = nullptr;
				return false;
			}

			CFArrayRef			 paths_to_watch = CFArrayCreate(kCFAllocatorDefault, reinterpret_cast<const void**>(&cf_path), 1, &kCFTypeArrayCallBacks);
			FSEventStreamContext stream_ctx		= {0, &ctx, nullptr, nullptr, nullptr};

			const FSEventStreamCreateFlags flags  = kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagNoDefer;
			FSEventStreamRef			   stream = FSEventStreamCreate(kCFAllocatorDefault, &editor_file_watch_platform_state_t::on_fsevents_callback, &stream_ctx, paths_to_watch, kFSEventStreamEventIdSinceNow, 0.05, flags);

			CFRelease(paths_to_watch);
			CFRelease(cf_path);

			if (stream == nullptr)
			{
				BRC_ERR("failed to create FSEventStream for directory {0}", ctx.canonical_root);

				for (u8 close_i = 0; close_i < i; ++close_i)
				{
					FSEventStreamStop(_platform_state->streams[close_i]);
					FSEventStreamInvalidate(_platform_state->streams[close_i]);
					FSEventStreamRelease(_platform_state->streams[close_i]);
				}

				dispatch_release(_platform_state->queue);
				delete _platform_state;
				_platform_state = nullptr;
				return false;
			}

			FSEventStreamSetDispatchQueue(stream, _platform_state->queue);

			if (!FSEventStreamStart(stream))
			{
				BRC_ERR("failed to start FSEventStream for directory {0}", ctx.canonical_root);
				FSEventStreamInvalidate(stream);
				FSEventStreamRelease(stream);

				for (u8 close_i = 0; close_i < i; ++close_i)
				{
					FSEventStreamStop(_platform_state->streams[close_i]);
					FSEventStreamInvalidate(_platform_state->streams[close_i]);
					FSEventStreamRelease(_platform_state->streams[close_i]);
				}

				dispatch_release(_platform_state->queue);
				delete _platform_state;
				_platform_state = nullptr;
				return false;
			}

			_platform_state->streams[i] = stream;
		}

		return true;
#endif
#endif
	}

	void editor_file_watch_controller_t::uninit()
	{
		BRC_ASSERT(is_main_thread());
		BRC_ASSERT(_platform_state != nullptr);

#ifdef BRC_PLATFORM_WINDOWS
		_stop_requested.store(true, std::memory_order_release);

		for (editor_file_watch_platform_state_t::watch_t& watch : _platform_state->watches)
			CancelIoEx(watch.handle, &watch.overlapped);

		PostQueuedCompletionStatus(_platform_state->completion_port, 0, 0, nullptr);
		_worker_thread.join();

		for (editor_file_watch_platform_state_t::watch_t& watch : _platform_state->watches)
			CloseHandle(watch.handle);

		CloseHandle(_platform_state->completion_port);
#elif defined(BRC_PLATFORM_OSX)
		_stop_requested.store(true, std::memory_order_release);

		for (FSEventStreamRef& stream : _platform_state->streams)
		{
			if (stream == nullptr)
				continue;

			FSEventStreamStop(stream);
			FSEventStreamInvalidate(stream);
			FSEventStreamRelease(stream);
			stream = nullptr;
		}

		if (_platform_state->queue != nullptr)
		{
			dispatch_sync_f(_platform_state->queue, nullptr, &flush_dispatch_queue_noop);
			dispatch_release(_platform_state->queue);
			_platform_state->queue = nullptr;
		}
#endif

		delete _platform_state;
		_platform_state = nullptr;

		editor_file_change_t raw_change = {};

		while (_raw_changes.try_dequeue(_raw_change_consumer, raw_change))
		{
		}

		_pending_changes.clear();
		_changes.resize(0);
		_stop_requested.store(false, std::memory_order_relaxed);

		for (string_t& root_path : _root_paths)
			root_path.resize(0);

		for (u64& root_path_hash_seed : _root_path_hash_seeds)
			root_path_hash_seed = 0;
	}

	void editor_file_watch_controller_t::tick()
	{
		BRC_ASSERT(is_main_thread());
		BRC_ASSERT(_platform_state != nullptr);

		_changes.resize(0);

		const i64			 now_us			  = time_t::get_cpu_microseconds();
		editor_file_change_t raw_change		  = {};
		u32					 raw_change_count = 0;

		while (raw_change_count < EDITOR_FILE_RAW_CHANGE_MAX_PER_TICK && _raw_changes.try_dequeue(_raw_change_consumer, raw_change))
		{
			const sid_t pending_change_id = hashing_t::hash_u64_combine(raw_change.path_id, raw_change.root);

			if (raw_change.previous_path_id != NULL_SID && raw_change.previous_path_id != raw_change.path_id)
			{
				const sid_t previous_id = hashing_t::hash_u64_combine(raw_change.previous_path_id, raw_change.root);
				const auto	previous	= _pending_changes.find(previous_id);

				if (previous != _pending_changes.end())
				{
					if (previous->second.change.previous_path_id != NULL_SID)
						raw_change.previous_path_id = previous->second.change.previous_path_id;

					_pending_changes.erase(previous);
				}
			}

			pending_change_t& pending = _pending_changes.try_emplace(pending_change_id).first->second;

			// A write following a rename still belongs to the original path.
			if (raw_change.previous_path_id == NULL_SID || raw_change.previous_path_id == raw_change.path_id)
				raw_change.previous_path_id = pending.change.previous_path_id;

			pending.change		  = std::move(raw_change);
			pending.ready_time_us = now_us + EDITOR_FILE_CHANGE_DEBOUNCE_US;
			++raw_change_count;
		}

		for (auto it = _pending_changes.begin(); it != _pending_changes.end() && _changes.size() < EDITOR_FILE_CHANGE_MAX_PER_TICK;)
		{
			if (it->second.ready_time_us > now_us)
			{
				++it;
				continue;
			}

			_changes.push_back(std::move(it->second.change));
			it = _pending_changes.erase(it);
		}
	}

#ifdef BRC_PLATFORM_OSX
	void editor_file_watch_controller_t::on_osx_fsevents(u8 root_index, size_t num_events, const char* const* event_paths, const u32* event_flags)
	{
		if (_stop_requested.load(std::memory_order_acquire) || _platform_state == nullptr)
			return;

		editor_file_watch_platform_state_t::stream_context_t& ctx		   = _platform_state->contexts[root_index];
		const auto											  root		   = static_cast<editor_file_watch_root_e>(root_index);
		const string_t&										  root_prefix  = ctx.canonical_root;
		const size_t										  prefix_len   = root_prefix.size();
		bool												  changes_lost = false;

		constexpr u32 lost_flags	 = kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagUserDropped | kFSEventStreamEventFlagKernelDropped | kFSEventStreamEventFlagRootChanged;
		constexpr u32 relevant_flags = kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemRemoved | kFSEventStreamEventFlagItemModified | kFSEventStreamEventFlagItemRenamed;

		for (size_t i = 0; i < num_events; ++i)
		{
			const u32 flags = event_flags[i];

			if ((flags & lost_flags) != 0)
			{
				ctx.previous_asset_id = NULL_SID;
				changes_lost		  = true;
				continue;
			}

			if ((flags & relevant_flags) == 0)
				continue;

			const char* raw_path = event_paths[i];

			if (raw_path == nullptr)
				continue;

			const size_t raw_len = std::strlen(raw_path);

			if (raw_len <= prefix_len || std::strncmp(raw_path, root_prefix.c_str(), prefix_len) != 0 || raw_path[prefix_len] != '/')
				continue;

			const char*	 rel_start = raw_path + prefix_len + 1;
			const size_t rel_len   = raw_len - prefix_len - 1;

			if (rel_len == 0 || rel_len >= EDITOR_FILE_WATCH_PATH_CAPACITY)
			{
				changes_lost = true;
				continue;
			}

			char relative_path[EDITOR_FILE_WATCH_PATH_CAPACITY] = {};
			BRC_MEMCPY(relative_path, rel_start, rel_len);
			relative_path[rel_len] = '\0';

			const bool is_renamed = (flags & kFSEventStreamEventFlagItemRenamed) != 0;
			const bool exists_now = is_renamed && access(raw_path, F_OK) == 0;

			editor_file_change_t change = {.root = root};

			if (root == editor_file_watch_root_e::assets)
			{
				change.relative_path.assign(relative_path, rel_len);

				if (is_renamed && exists_now && ctx.previous_asset_id != NULL_SID)
				{
					change.previous_path_id = ctx.previous_asset_id;
					ctx.previous_asset_id	= NULL_SID;
				}
				else if (!is_renamed)
				{
					ctx.previous_asset_id = NULL_SID;
				}
			}

			for (size_t c = 0; c < rel_len; ++c)
				relative_path[c] = static_cast<char>(std::tolower(static_cast<unsigned char>(relative_path[c])));

			if (root != editor_file_watch_root_e::assets || !is_temporary_asset_file({relative_path, rel_len}))
			{
				change.path_id = hashing_t::hash_u64(_root_path_hash_seeds[root_index], relative_path, rel_len);

				if (root == editor_file_watch_root_e::assets && is_renamed && !exists_now)
					ctx.previous_asset_id = change.path_id;

				if (!_raw_changes.enqueue(_raw_change_producer, std::move(change)))
					changes_lost = true;
			}
		}

		if (changes_lost)
		{
			BRC_ERR("file watch notification failed or overflowed for {0}; file changes were lost", _root_paths[root_index]);
			_raw_changes.enqueue(_raw_change_producer, {.path_id = NULL_SID, .root = root});
		}
	}
#endif

	void editor_file_watch_controller_t::worker_loop()
	{
#ifdef BRC_PLATFORM_WINDOWS
#ifdef TRACY_ENABLE
		tracy::SetThreadName("editor file watch");
#endif

		sid_t previous_asset_path_id = NULL_SID;

		while (!_stop_requested.load(std::memory_order_acquire))
		{
			DWORD		bytes_transferred = 0;
			ULONG_PTR	completion_key	  = 0;
			OVERLAPPED* overlapped		  = nullptr;
			const BOOL	completed		  = GetQueuedCompletionStatus(_platform_state->completion_port, &bytes_transferred, &completion_key, &overlapped, INFINITE);

			if (_stop_requested.load(std::memory_order_acquire) || completion_key == 0)
				break;

			const u8									 root_index = static_cast<u8>(completion_key - 1);
			editor_file_watch_platform_state_t::watch_t& watch		= _platform_state->watches[root_index];

			if (root_index == static_cast<u8>(editor_file_watch_root_e::assets) && (completed == FALSE || bytes_transferred == 0))
				previous_asset_path_id = NULL_SID;

			if (completed == FALSE)
			{
				BRC_ERR("file watch notification failed for {0}, error {1}; file changes were lost", _root_paths[root_index], GetLastError());
				_raw_changes.enqueue(_raw_change_producer, {.path_id = NULL_SID, .root = static_cast<editor_file_watch_root_e>(root_index)});
			}
			else if (bytes_transferred == 0)
			{
				BRC_ERR("file watch notification buffer overflowed for {0}; file changes were lost", _root_paths[root_index]);
				_raw_changes.enqueue(_raw_change_producer, {.path_id = NULL_SID, .root = static_cast<editor_file_watch_root_e>(root_index)});
			}
			else
			{
				u32	 offset		  = 0;
				bool changes_lost = false;

				while (offset < bytes_transferred)
				{
					const FILE_NOTIFY_INFORMATION& notification									  = *reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(watch.buffer + offset);
					char						   relative_path[EDITOR_FILE_WATCH_PATH_CAPACITY] = {};
					const int relative_path_size = WideCharToMultiByte(CP_UTF8, 0, notification.FileName, static_cast<int>(notification.FileNameLength / sizeof(wchar_t)), relative_path, EDITOR_FILE_WATCH_PATH_CAPACITY - 1, nullptr, nullptr);

					if (relative_path_size == 0)
						changes_lost = true;
					else
					{
						relative_path[relative_path_size] = '\0';

						const size_t size = static_cast<size_t>(relative_path_size);
						const auto	 root = static_cast<editor_file_watch_root_e>(root_index);

						for (size_t i = 0; i < size; ++i)
						{
							if (relative_path[i] == '\\')
								relative_path[i] = '/';
						}

						editor_file_change_t change = {.root = root};

						if (root == editor_file_watch_root_e::assets)
						{
							change.relative_path.assign(relative_path, size);

							if (notification.Action == FILE_ACTION_RENAMED_NEW_NAME)
								change.previous_path_id = previous_asset_path_id;

							previous_asset_path_id = NULL_SID;
						}

						for (size_t i = 0; i < size; ++i)
							relative_path[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(relative_path[i])));

						if (root != editor_file_watch_root_e::assets || !is_temporary_asset_file({relative_path, size}))
						{
							change.path_id = hashing_t::hash_u64(_root_path_hash_seeds[root_index], relative_path, size);

							if (root == editor_file_watch_root_e::assets && notification.Action == FILE_ACTION_RENAMED_OLD_NAME)
								previous_asset_path_id = change.path_id;

							if (!_raw_changes.enqueue(_raw_change_producer, std::move(change)))
								changes_lost = true;
						}
					}

					if (notification.NextEntryOffset == 0)
						break;

					offset += notification.NextEntryOffset;
				}

				if (changes_lost)
				{
					BRC_ERR("failed to queue one or more file watch notifications for {0}; file changes were lost", _root_paths[root_index]);
					_raw_changes.enqueue(_raw_change_producer, {.path_id = NULL_SID, .root = static_cast<editor_file_watch_root_e>(root_index)});
				}
			}

			if (!request_file_notifications(watch))
			{
				BRC_ERR("failed to continue watching directory {0}, error {1}; future file changes will be lost", _root_paths[root_index], GetLastError());
				break;
			}
		}
#endif
	}
}
