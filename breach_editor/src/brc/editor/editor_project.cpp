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
#include "editor/editor_project.hpp"
#include "editor/editor_project_workspace_sync.hpp"
#include "editor/editor_upgrader.hpp"
#include "editor/plugin/plugin_compiler.hpp"

#include <brc/core/io/file_system.hpp>
#include <brc/core/io/log.hpp>
#include <brc/core/platform/process.hpp>
#include <brc/core/reflection/reflection_registry.hpp>
#include <brc/core/runtime/engine/engine_runtime.hpp>
#include <brc/core/runtime/plugin/game_plugin_api.hpp>
#include <brc/core/serialization/serialization.hpp>
#include <brc/core/vendor/nhlohmann/json.hpp>

#include <cstddef>

namespace brc
{
	editor_project_reflection_t g_reflect_editor_project = {};

	void editor_project_settings_data_t::normalize(const editor_project_settings_data_t* previous)
	{
		project_settings.normalize(previous != nullptr ? &previous->project_settings : nullptr);
	}

	editor_project_t editor_project_t::make_default_project(const char* path)
	{
		editor_project_t project = {};
		project.refresh_runtime(path);
		project.settings.last_world_guid = NULL_SID;
		return project;
	}

	bool editor_project_t::save(const char* path)
	{
		nlohmann::json js = nlohmann::json::object();

		if (!reflection_registry_t::get().type_to_json(type_id_t<editor_project_t>::value, this, nullptr, js))
		{
			BRC_ERR("failed to serialize project settings {0}", path);
			return false;
		}

		string_t contents = {};

		try
		{
			editor_upgrader_t::write_project_wire_versions(js);
			js["layout"] = layout;
			contents	 = js.dump(4);
		}
		catch (const nlohmann::json::exception& error)
		{
			BRC_ERR("failed to serialize project {0}: {1}", path, error.what());
			return false;
		}

		if (!serializer_t::write_to_file(path, contents))
		{
			BRC_ERR("failed to write project {0}", path);
			return false;
		}

		return true;
	}

	namespace
	{
		bool load_project_from_file(const char* path, editor_project_t& out_project)
		{
			if (path == nullptr || path[0] == '\0' || !file_system_t::exists(path))
				return false;

			const string_t& contents = file_system_t::read_file_as_string(path);
			nlohmann::json	js		 = nlohmann::json::parse(contents, nullptr, false);

			if (js.is_discarded())
			{
				BRC_ERR("failed to parse project {0}", path);
				return false;
			}

			editor_project_t project = {};

			try
			{
				editor_upgrader_t::validate_project_file(js);

				const bool converted = reflection_registry_t::get().type_from_json(type_id_t<editor_project_t>::value, &project, nullptr, js);

				if (!converted)
				{
					BRC_ERR("failed to deserialize project settings {0}", path);
					return false;
				}

				project.layout = js.value("layout", editor_layout_t{});
			}
			catch (const nlohmann::json::exception& error)
			{
				BRC_ERR("failed to deserialize project {0}: {1}", path, error.what());
				return false;
			}

			size_t primary_count = 0;

			for (const editor_layout_window_t& window : project.layout.windows)
				primary_count += window.is_primary ? 1 : 0;

			if (!project.layout.windows.empty() && primary_count != 1)
			{
				BRC_ERR("project layout must contain exactly one primary window: {0}", path);
				return false;
			}

			project.settings.normalize();
			project.refresh_runtime(path);
			out_project = std::move(project);
			return true;
		}
	}

	bool editor_project_t::try_validate(const char* path)
	{
		editor_project_t project = {};

		return load_project_from_file(path, project);
	}

	bool editor_project_t::try_load(const char* path)
	{
		editor_project_t project = {};

		if (!load_project_from_file(path, project))
			return false;

		*this = std::move(project);
		engine_runtime_t::get().update_project_settings(settings.project_settings);

		const string_t project_dir = file_system_t::get_directory_of_file(_runtime.path.c_str());
		editor_project_workspace_sync_t::sync_shader_workspace(project_dir, _runtime.intermediate_path);

		return true;
	}

	void editor_project_t::prepare_plugin_workspace() const
	{
		if (!file_system_t::ensure_directory(_runtime.library_path.c_str()))
			BRC_ERR("could not create project library directory {0}", _runtime.library_path);

		const string_t resources_dir = file_system_t::get_resources_directory();

		if (resources_dir.empty())
			return;

		const string_t assets_path = resources_dir + "assets/";
		const string_t sdk_path	   = assets_path + "breach_sdk/";

		if (!file_system_t::is_directory(sdk_path.c_str()))
			return;

		const string_t project_dir = file_system_t::get_directory_of_file(_runtime.path.c_str());
		const string_t build_path  = file_system_t::get_absolute_path(_runtime.plugin_intermediate_path.c_str());
		editor_project_workspace_sync_t::sync_agent_workspace(project_dir, _runtime.intermediate_path, assets_path, sdk_path, sdk_path + plugin_compiler_t::get_cmake_relative_path(), build_path);
	}

	bool editor_project_t::ensure_plugin_project(string_t& diagnostics)
	{
		diagnostics					 = "Could not generate the C++ project. See the editor log for details.";
		const string_t resources_dir = file_system_t::get_resources_directory();

		if (resources_dir.empty())
			return false;

		const string_t assets_path	 = resources_dir + "assets/";
		const string_t sdk_path		 = assets_path + "breach_sdk/";
		const string_t template_path = assets_path + "packaging/templates/plugin/";
		const string_t settings_path = sdk_path + "build_settings.json";
		const string_t cmake_path	 = sdk_path + plugin_compiler_t::get_cmake_relative_path();
		const string_t package_path	 = sdk_path + "cmake/BreachConfig.cmake";

		const bool sdk_ready = file_system_t::exists(settings_path.c_str()) && file_system_t::exists(cmake_path.c_str()) && file_system_t::exists(package_path.c_str());

		if (!sdk_ready)
		{
			diagnostics = "C++ project generation requires a complete Breach SDK at " + sdk_path;
			BRC_ERR("{0}", diagnostics);
			return false;
		}

		const string_t		 settings_text = file_system_t::read_file_as_string(settings_path.c_str());
		const nlohmann::json settings	   = nlohmann::json::parse(settings_text, nullptr, false);

		if (settings.is_discarded() || !settings.is_object())
		{
			BRC_ERR("could not read SDK build settings at {0}", settings_path);
			return false;
		}

		string_t generator		  = {};
		string_t architecture	  = {};
		string_t compiler_version = {};
#ifdef BRC_PLATFORM_WINDOWS
		string_t toolset	 = {};
		string_t windows_sdk = {};
#elif defined(BRC_PLATFORM_OSX)
		string_t osx_deployment_target = {};
#endif

		try
		{
			const nlohmann::json& build_info	= settings.at("build_info");
			const i32			  format		= settings.at("sdk_format").get<i32>();
			const string_t		  configuration = settings.at("configuration").get<string_t>();
			const string_t		  build_id		= build_info.at("build_id").get<string_t>();

			if (format != 1 || configuration != BRC_CONFIGURATION || build_id != BRC_BUILD)
			{
				diagnostics = "SDK does not match this editor build (" + string_t(BRC_BUILD) + ", " + BRC_CONFIGURATION + "): " + settings_path;
				BRC_ERR("{0}", diagnostics);
				return false;
			}

			settings.at("generator").get_to(generator);
			settings.at("architecture").get_to(architecture);
			settings.at("compiler_version").get_to(compiler_version);
#ifdef BRC_PLATFORM_WINDOWS
			settings.at("toolset").get_to(toolset);
			settings.at("windows_sdk").get_to(windows_sdk);
#elif defined(BRC_PLATFORM_OSX)
			settings.at("osx_deployment_target").get_to(osx_deployment_target);
#endif
		}
		catch (const nlohmann::json::exception& error)
		{
			diagnostics = "Invalid SDK build settings at " + settings_path + ": " + error.what();
			BRC_ERR("{0}", diagnostics);
			return false;
		}

#ifdef BRC_PLATFORM_WINDOWS
		const bool valid_generator = generator.starts_with("Visual Studio ") && !architecture.empty();

		if (!valid_generator || toolset.empty() || windows_sdk.empty() || compiler_version.empty())
		{
			BRC_ERR("SDK is missing the Visual Studio settings needed to generate a solution: {0}", settings_path);
			return false;
		}
#elif defined(BRC_PLATFORM_OSX)
		const bool valid_generator = generator == "Xcode" && !architecture.empty();

		if (!valid_generator || osx_deployment_target.empty() || compiler_version.empty())
		{
			BRC_ERR("SDK is missing the Xcode settings needed to generate a project: {0}", settings_path);
			return false;
		}
#endif

		const string_t source_path	= file_system_t::get_absolute_path(_runtime.plugin_source_path.c_str());
		const string_t build_path	= file_system_t::get_absolute_path(_runtime.plugin_intermediate_path.c_str());
		const string_t library_path = file_system_t::get_absolute_path(_runtime.plugin_library_path.c_str());

		if (source_path.empty() || build_path.empty() || library_path.empty())
		{
			BRC_ERR("could not resolve plugin project paths for {0}", _runtime.path);
			return false;
		}

		const bool directories_ready = file_system_t::ensure_directory(source_path.c_str()) && file_system_t::ensure_directory(build_path.c_str());

		if (!directories_ready)
		{
			BRC_ERR("could not create plugin project directories for {0}", _runtime.path);
			return false;
		}

		const string_t game_editor_path = source_path + "editor/";

		if (!file_system_t::ensure_directory(game_editor_path.c_str()))
		{
			BRC_ERR("could not create editor source directory in {0}", source_path);
			return false;
		}

		if (file_system_t::exists((source_path + "runtime/CMakeLists.txt").c_str()))
		{
			BRC_ERR("C++ project at {0} uses the old two-DLL layout. Move game sources to Source and merge editor hooks into game_plugin.cpp before regenerating.", source_path);
			return false;
		}

		for (const char* name : {"CMakeLists.txt",
								 ".clang-format",
								 "game_plugin.cpp",
								 "game_world.hpp",
								 "game_world.cpp",
								 "game_components.hpp",
								 "game_plugin_type_registry.hpp",
								 "game_plugin_type_registry.cpp",
								 "editor/game_editor.hpp",
								 "editor/game_editor.cpp",
								 "editor/game_editor_example_panel.hpp",
								 "editor/game_editor_example_panel.cpp",
								 "editor/game_editor_type_registry.hpp",
								 "editor/game_editor_type_registry.cpp"})
		{
			const string_t destination = source_path + name;

			if (file_system_t::exists(destination.c_str()))
				continue;

			const string_t source = template_path + name;

			if (!file_system_t::copy_file(source.c_str(), destination.c_str()))
			{
				BRC_ERR("could not create plugin project source {0}", destination);
				return false;
			}
		}

		const string_t signature_path = _runtime.plugin_intermediate_path + "breach_generation.txt";
		const string_t signature	  = "game-plugin-v3\n" + sdk_path + "\n" + source_path + "\n" + library_path + "\n" + _runtime.name + "\n" + settings_text;
		const bool	   fresh		  = !file_system_t::exists(signature_path.c_str()) || file_system_t::read_file_as_string(signature_path.c_str()) != signature;
		string_t	   command		  = "\"" + cmake_path + "\" -S \"" + source_path + "\" -B \"" + build_path + "\"";
#ifdef BRC_PLATFORM_WINDOWS
		command += " -G \"" + generator + "\" -A \"" + architecture + ",version=" + windows_sdk + "\" -T \"" + toolset + "\"";
		command += " \"-DBreach_DIR=" + sdk_path + "cmake\"";
		command += " \"-DBRC_GAME_PROJECT_NAME=" + _runtime.name + "\"";
		command += " \"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=" + library_path + "\"";
		command += " \"-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY=" + library_path + "\"";
#elif defined(BRC_PLATFORM_OSX)
		command += " -G \"" + generator + "\"";
		command += " \"-DCMAKE_OSX_ARCHITECTURES=" + architecture + "\"";
		command += " \"-DCMAKE_OSX_DEPLOYMENT_TARGET=" + osx_deployment_target + "\"";
		command += " \"-DBreach_DIR=" + sdk_path + "cmake\"";
		command += " \"-DBRC_GAME_PROJECT_NAME=" + _runtime.name + "\"";
		command += " \"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=" + library_path + "\"";
		command += " \"-DCMAKE_LIBRARY_OUTPUT_DIRECTORY=" + library_path + "\"";
		command += " \"-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY=" + library_path + "\"";
#endif

		if (fresh)
			command += " --fresh";

		BRC_INFO("generating plugin game project in {0}", build_path);

		const process_execute_result_t result	= process_t::execute(command.c_str());
		const string_t				   log_path = _runtime.plugin_intermediate_path + "generation.log";
		const string_t				   log		= command + "\n\n" + result.output;

		if (!serializer_t::write_to_file(log_path.c_str(), log))
			BRC_ERR("could not save plugin project generation log to {0}", log_path);

		if (!result.started || result.exit_code != 0)
		{
#ifdef BRC_PLATFORM_WINDOWS
			diagnostics = "CMake could not generate the game project. Check the generation log below. If build tools are missing, use Visual Studio Installer to add Desktop development with C++ for " + generator + " (" + architecture + ", " + toolset +
						  ", MSVC " + compiler_version + " or newer) and Windows SDK " + windows_sdk + ". Then choose Recompile C++ Project.\n\n" + log_path;
#elif defined(BRC_PLATFORM_OSX)
			diagnostics = "CMake could not generate the Xcode project. Check the generation log below. Ensure Xcode and Command Line Tools are installed for " + generator + " (" + architecture + ", macOS " + osx_deployment_target + "+, AppleClang " +
						  compiler_version + "). Then choose Recompile C++ Project.\n\n" + log_path;
#endif

			BRC_ERR("{0} (exit {1})\n{2}", diagnostics, result.exit_code, result.output);
			return false;
		}

		if (!serializer_t::write_to_file(signature_path.c_str(), signature))
		{
			BRC_ERR("could not save plugin project generation settings to {0}", signature_path);
			return false;
		}

		diagnostics.resize(0);
		BRC_INFO("plugin game solution ready in {0}", build_path);
		return true;
	}

	void editor_project_t::refresh_runtime(const char* path)
	{
		_runtime = {};

		_runtime.path = path;
		file_system_t::fix_path(_runtime.path);

		_runtime.name	   = file_system_t::get_filename_from_path(path);
		const string_t dir = file_system_t::get_directory_of_file(_runtime.path.c_str());

		_runtime.assets_path			  = dir + "assets/";
		_runtime.cache_path				  = dir + "Cache/";
		_runtime.game_assets_path		  = _runtime.assets_path + "_game_assets/";
		_runtime.cook_path				  = dir + "Cooked/";
		_runtime.intermediate_path		  = dir + "Intermediate/";
		_runtime.library_path			  = dir + "Library/";
		_runtime.plugin_source_path		  = dir + "Source/";
		_runtime.plugin_intermediate_path = _runtime.intermediate_path + "Plugin/" + BRC_BUILD + "/" + BRC_CONFIGURATION + "/";
		_runtime.plugin_library_path	  = _runtime.library_path + "Plugin/" + std::to_string(GAME_PLUGIN_ABI_VERSION) + "/" + std::to_string(GAME_PLUGIN_API_VERSION) + "/";

		if (!file_system_t::exists(_runtime.assets_path.c_str()))
			file_system_t::create_directory(_runtime.assets_path.c_str());

		if (!file_system_t::exists(_runtime.cache_path.c_str()))
			file_system_t::create_directory(_runtime.cache_path.c_str());

		if (!file_system_t::exists(_runtime.game_assets_path.c_str()))
			file_system_t::create_directory(_runtime.game_assets_path.c_str());

		if (!file_system_t::exists(_runtime.cook_path.c_str()))
			file_system_t::create_directory(_runtime.cook_path.c_str());
	}

}

namespace brc
{
	editor_project_reflection_t::editor_project_reflection_t()
	{
		reflection_registry_t& registry = reflection_registry_t::get();
		registry.register_type({
			.name		  = "editor_project_settings_data_t",
			.display_name = "Editor Project Settings",
			.fields =
				{
					{.name = "last_world_guid", .display_name = "Last World GUID", .offset = offsetof(editor_project_settings_data_t, last_world_guid), .size = sizeof(sid_t), .flags = reflected_field_flag_no_ui, .type = reflected_value_type_e::u64},
					{.name		   = "project_settings",
					 .display_name = "Project",
					 .sub_type_id  = type_id_t<project_settings_t>::value,
					 .offset	   = offsetof(editor_project_settings_data_t, project_settings),
					 .size		   = sizeof(project_settings_t),
					 .type		   = reflected_value_type_e::object},
				},
			.type_id   = type_id_t<editor_project_settings_data_t>::value,
			.size	   = sizeof(editor_project_settings_data_t),
			.alignment = alignof(editor_project_settings_data_t),
		});
		registry.register_type({
			.name		  = "editor_project_t",
			.display_name = "Project Settings",
			.fields =
				{
					{.name		   = "settings",
					 .display_name = "Settings",
					 .sub_type_id  = type_id_t<editor_project_settings_data_t>::value,
					 .offset	   = offsetof(editor_project_t, settings),
					 .size		   = sizeof(editor_project_settings_data_t),
					 .type		   = reflected_value_type_e::object},
				},
			.type_id   = type_id_t<editor_project_t>::value,
			.size	   = sizeof(editor_project_t),
			.alignment = alignof(editor_project_t),
		});
	}
}
