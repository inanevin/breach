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

#include "editor/editor_project_workspace_sync.hpp"
#include "editor/editor_directories.hpp"
#include "editor/plugin/plugin_compiler.hpp"

#include <brc/core/common/hashing.hpp>
#include <brc/core/data/string_util.hpp>
#include <brc/core/data/vector.hpp>
#include <brc/core/io/file_system.hpp>
#include <brc/core/io/log.hpp>
#include <brc/core/serialization/serialization.hpp>
#include <brc/core/vendor/nhlohmann/json.hpp>

#include <algorithm>
#include <cstdio>

namespace brc
{
	void editor_project_workspace_sync_t::sync_codex_config(const string_t& project_dir, const string_t& abs_project_dir, const string_t& abs_mcp_exe)
	{
		const string_t codex_dir = project_dir + ".codex/";

		if (!file_system_t::ensure_directory(codex_dir.c_str()))
		{
			BRC_WARN("could not create Codex config directory at {0}", codex_dir);
			return;
		}

		string_t toml_exe = abs_mcp_exe;
		string_util::replace_all(toml_exe, "\\", "\\\\");
		string_util::replace_all(toml_exe, "\"", "\\\"");

		string_t toml_project = abs_project_dir;
		string_util::replace_all(toml_project, "\\", "\\\\");
		string_util::replace_all(toml_project, "\"", "\\\"");

		const string_t command_line		 = "command = \"" + toml_exe + "\"";
		const string_t args_line		 = "args = [\"--project\", \"" + toml_project + "\"]";
		const string_t codex_config_path = codex_dir + "config.toml";
		string_t	   existing_text	 = {};

		if (file_system_t::exists(codex_config_path.c_str()))
			existing_text = file_system_t::read_file_as_string(codex_config_path.c_str());

		vector_t<string_t> lines = {};
		size_t			   pos	 = 0;

		while (pos < existing_text.size())
		{
			const size_t nl = existing_text.find('\n', pos);
			string_t	 ln = nl == string_t::npos ? existing_text.substr(pos) : existing_text.substr(pos, nl - pos);

			if (!ln.empty() && ln.back() == '\r')
				ln.pop_back();

			lines.push_back(std::move(ln));

			if (nl == string_t::npos)
				break;

			pos = nl + 1;
		}

		size_t section_start = string_t::npos;
		size_t section_end	 = lines.size();

		for (size_t i = 0; i < lines.size(); ++i)
		{
			const string_t& ln	  = lines[i];
			size_t			first = 0;

			while (first < ln.size() && (ln[first] == ' ' || ln[first] == '\t'))
				++first;

			if (first >= ln.size() || ln[first] != '[')
				continue;

			if (section_start != string_t::npos)
			{
				section_end = i;
				break;
			}

			const size_t hash_pos = ln.find('#', first);
			size_t		 last	  = hash_pos == string_t::npos ? ln.size() : hash_pos;

			while (last > first && (ln[last - 1] == ' ' || ln[last - 1] == '\t'))
				--last;

			if (ln.compare(first, last - first, "[mcp_servers.breach]") == 0)
				section_start = i;
		}

		if (section_start != string_t::npos)
		{
			bool replaced_command = false;
			bool replaced_args	  = false;

			for (size_t i = section_start + 1; i < section_end; ++i)
			{
				const string_t& ln	  = lines[i];
				size_t			first = 0;

				while (first < ln.size() && (ln[first] == ' ' || ln[first] == '\t'))
					++first;

				if (first >= ln.size() || ln[first] == '#')
					continue;

				const size_t eq = ln.find('=', first);

				if (eq == string_t::npos)
					continue;

				size_t key_end = eq;

				while (key_end > first && (ln[key_end - 1] == ' ' || ln[key_end - 1] == '\t'))
					--key_end;

				if (!replaced_command && ln.compare(first, key_end - first, "command") == 0)
				{
					lines[i]		 = command_line;
					replaced_command = true;
				}
				else if (!replaced_args && ln.compare(first, key_end - first, "args") == 0)
				{
					lines[i]	  = args_line;
					replaced_args = true;
				}
			}

			if (!replaced_args)
				lines.insert(lines.begin() + static_cast<ptrdiff_t>(section_start + 1), args_line);

			if (!replaced_command)
				lines.insert(lines.begin() + static_cast<ptrdiff_t>(section_start + 1), command_line);
		}
		else
		{
			if (!lines.empty() && !lines.back().empty())
				lines.push_back("");

			lines.push_back("[mcp_servers.breach]");
			lines.push_back(command_line);
			lines.push_back(args_line);
		}

		string_t desired_text = {};
		desired_text.reserve(existing_text.size() + 256);

		for (const string_t& ln : lines)
		{
			desired_text += ln;
			desired_text += '\n';
		}

		if (desired_text == existing_text)
			return;

		if (!serializer_t::write_to_file(codex_config_path.c_str(), desired_text))
			BRC_WARN("could not write Codex MCP config at {0}", codex_config_path);
	}

	void editor_project_workspace_sync_t::sync_mcp_config(const string_t& project_dir, const string_t& abs_mcp_exe)
	{
		if (abs_mcp_exe.empty() || !file_system_t::exists(abs_mcp_exe.c_str()))
			return;

		string_t abs_project_dir = file_system_t::get_absolute_path(project_dir.c_str());
		file_system_t::fix_path(abs_project_dir);

#ifdef BRC_PLATFORM_WINDOWS
		while (abs_project_dir.size() > 3 && abs_project_dir.back() == '/')
			abs_project_dir.pop_back();
#else
		while (abs_project_dir.size() > 1 && abs_project_dir.back() == '/')
			abs_project_dir.pop_back();
#endif

		const string_t mcp_config_path = project_dir + ".mcp.json";
		nlohmann::json root			   = nlohmann::json::object();
		string_t	   existing_text   = {};

		if (file_system_t::exists(mcp_config_path.c_str()))
		{
			existing_text				= file_system_t::read_file_as_string(mcp_config_path.c_str());
			const nlohmann::json parsed = nlohmann::json::parse(existing_text, nullptr, false);

			if (!parsed.is_discarded() && parsed.is_object())
				root = parsed;
		}

		if (!root.contains("mcpServers") || !root["mcpServers"].is_object())
			root["mcpServers"] = nlohmann::json::object();

		root["mcpServers"]["breach"] = {
			{"command", abs_mcp_exe},
			{"args", nlohmann::json::array({"--project", abs_project_dir})},
		};

		const string_t desired_text = root.dump(4) + "\n";

		if (desired_text != existing_text)
		{
			if (!serializer_t::write_to_file(mcp_config_path.c_str(), desired_text))
				BRC_WARN("could not write MCP config at {0}", mcp_config_path);
		}

		sync_codex_config(project_dir, abs_project_dir, abs_mcp_exe);
	}

	void editor_project_workspace_sync_t::sync_shader_tools_config(const string_t& project_dir)
	{
		const string_t config_path	= project_dir + "shadertoolsconfig.json";
		const bool	   file_existed = file_system_t::exists(config_path.c_str());
		nlohmann::json root			= nlohmann::json::object();
		bool		   changed		= !file_existed;

		if (file_existed)
		{
			const string_t		 existing_text = file_system_t::read_file_as_string(config_path.c_str());
			const nlohmann::json parsed		   = nlohmann::json::parse(existing_text, nullptr, false, true);

			if (parsed.is_discarded() || !parsed.is_object())
			{
				BRC_WARN("could not parse shadertoolsconfig.json at {0}; skipping update", config_path);
				return;
			}

			root = parsed;
		}

		if (!root.contains("root"))
		{
			root["root"] = true;
			changed		 = true;
		}

		if (!root.contains("hlsl.additionalIncludeDirectories") || !root["hlsl.additionalIncludeDirectories"].is_array())
		{
			root["hlsl.additionalIncludeDirectories"] = nlohmann::json::array();
			changed									  = true;
		}

		nlohmann::json& includes	= root["hlsl.additionalIncludeDirectories"];
		const auto		existing_it = std::find_if(includes.begin(), includes.end(), [](const nlohmann::json& item) { return item.is_string() && item.get<string_t>() == "Intermediate/Shaders"; });

		if (existing_it == includes.end())
		{
			includes.push_back("Intermediate/Shaders");
			changed = true;
		}

		if (!changed)
			return;

		const string_t desired_text = root.dump(4) + "\n";

		if (!serializer_t::write_to_file(config_path.c_str(), desired_text))
			BRC_WARN("could not write shadertoolsconfig.json at {0}", config_path);
	}

	void editor_project_workspace_sync_t::sync_vscode_shader_settings(const string_t& project_dir)
	{
		const string_t vscode_dir	 = project_dir + ".vscode/";
		const string_t settings_path = vscode_dir + "settings.json";
		const bool	   file_existed	 = file_system_t::exists(settings_path.c_str());
		nlohmann::json root			 = nlohmann::json::object();
		bool		   changed		 = !file_existed;

		if (file_existed)
		{
			const string_t		 existing_text = file_system_t::read_file_as_string(settings_path.c_str());
			const nlohmann::json parsed		   = nlohmann::json::parse(existing_text, nullptr, false, true);

			if (parsed.is_discarded() || !parsed.is_object())
			{
				BRC_WARN("could not parse VS Code settings at {0}; skipping shader include update", settings_path);
				return;
			}

			root = parsed;
		}

		if (!root.contains("shader-validator.includes") || !root["shader-validator.includes"].is_array())
		{
			root["shader-validator.includes"] = nlohmann::json::array();
			changed							  = true;
		}

		nlohmann::json& includes	= root["shader-validator.includes"];
		const auto		existing_it = std::find_if(includes.begin(), includes.end(), [](const nlohmann::json& item) { return item.is_string() && item.get<string_t>() == "${workspaceFolder}/Intermediate/Shaders"; });

		if (existing_it == includes.end())
		{
			includes.push_back("${workspaceFolder}/Intermediate/Shaders");
			changed = true;
		}

		if (!changed)
			return;

		if (!file_system_t::ensure_directory(vscode_dir.c_str()))
		{
			BRC_WARN("could not create VS Code config directory at {0}", vscode_dir);
			return;
		}

		const string_t desired_text = root.dump(4) + "\n";

		if (!serializer_t::write_to_file(settings_path.c_str(), desired_text))
			BRC_WARN("could not write VS Code settings at {0}", settings_path);
	}

	void editor_project_workspace_sync_t::sync_shader_workspace(const string_t& project_dir, const string_t& intermediate_path)
	{
		const string_t& editor_assets = editor_directories_t::get_editor_assets();

		if (editor_assets.empty())
			return;

		const string_t src_dir = editor_assets + "shaders/";

		if (!file_system_t::is_directory(src_dir.c_str()))
			return;

		sync_shader_tools_config(project_dir);
		sync_vscode_shader_settings(project_dir);

		vector_t<string_t> src_files = {};
		file_system_t::get_files_recursive(src_dir.c_str(), src_files);
		std::sort(src_files.begin(), src_files.end());

		u64 content_hash = hashing_t::hash_u64("shader-includes-v1");

		for (const string_t& src_file : src_files)
		{
			const string_t rel		= file_system_t::get_relative(src_dir.c_str(), src_file.c_str());
			const u64	   size		= file_system_t::get_file_size(src_file.c_str());
			const u64	   modified = file_system_t::get_last_modified_ticks(src_file.c_str());
			content_hash			= hashing_t::hash_u64(content_hash, rel.data(), rel.size());
			content_hash			= hashing_t::hash_u64_combine(content_hash, size, modified);
		}

		char sig_buf[64] = {};
		std::snprintf(sig_buf, sizeof(sig_buf), "shader-includes-v1\n%016llx\n", static_cast<unsigned long long>(content_hash));

		const string_t signature = sig_buf;
		const string_t dst_dir	 = intermediate_path + "Shaders/";
		const string_t sig_path	 = dst_dir + "sync_signature.txt";

		if (file_system_t::exists(sig_path.c_str()) && file_system_t::read_file_as_string(sig_path.c_str()) == signature)
			return;

		if (file_system_t::exists(dst_dir.c_str()))
		{
			vector_t<string_t> existing_files = {};
			file_system_t::get_files_recursive(dst_dir.c_str(), existing_files);

			for (const string_t& existing_file : existing_files)
				file_system_t::set_read_only(existing_file.c_str(), false);

			file_system_t::delete_directory(dst_dir.c_str());
		}

		if (!file_system_t::ensure_directory(dst_dir.c_str()))
		{
			BRC_WARN("could not create shader includes directory at {0}", dst_dir);
			return;
		}

		for (const string_t& src_file : src_files)
		{
			const string_t rel		  = file_system_t::get_relative(src_dir.c_str(), src_file.c_str());
			const string_t dst_file	  = dst_dir + rel;
			const string_t dst_parent = file_system_t::get_directory_of_file(dst_file.c_str());

			if (!dst_parent.empty() && !file_system_t::ensure_directory(dst_parent.c_str()))
			{
				BRC_WARN("could not create shader includes subdirectory {0}", dst_parent);
				continue;
			}

			if (!file_system_t::copy_file(src_file.c_str(), dst_file.c_str()))
			{
				BRC_WARN("could not copy shader include {0} to {1}", src_file, dst_file);
				continue;
			}

			file_system_t::set_read_only(dst_file.c_str(), true);
		}

		if (!serializer_t::write_to_file(sig_path.c_str(), signature))
			BRC_WARN("could not write shader includes sync signature {0}", sig_path);
	}

	void editor_project_workspace_sync_t::sync_agent_workspace(const string_t& project_dir, const string_t& intermediate_path, const string_t& assets_path, const string_t& sdk_path, const string_t& cmake_path, const string_t& build_path)
	{
		const string_t project_agents_path	= project_dir + "AGENTS.md";
		const string_t template_agents_path = assets_path + "packaging/templates/project/AGENTS.md";

		if (!file_system_t::exists(project_agents_path.c_str()) && file_system_t::exists(template_agents_path.c_str()))
		{
			if (!file_system_t::copy_file(template_agents_path.c_str(), project_agents_path.c_str()))
				BRC_WARN("could not create starter AGENTS.md at {0}", project_agents_path);
		}

		const string_t abs_sdk_path			 = file_system_t::get_absolute_path(sdk_path.c_str());
		const string_t abs_cmake_path		 = file_system_t::get_absolute_path(cmake_path.c_str());
		const string_t abs_assets_path		 = file_system_t::get_absolute_path(assets_path.c_str());
		const string_t abs_intermediate_path = file_system_t::get_absolute_path(intermediate_path.c_str());

		const string_t abs_mcp_exe = abs_sdk_path + plugin_compiler_t::get_mcp_relative_path();
		sync_mcp_config(project_dir, abs_mcp_exe);

		const string_t sdk_agent_dir = sdk_path + "agent/";

		if (!file_system_t::is_directory(sdk_agent_dir.c_str()))
			return;

		char version_buf[32] = {};
		std::snprintf(version_buf, sizeof(version_buf), "%u.%u.%u", static_cast<u32>(BRC_MAJOR), static_cast<u32>(BRC_MINOR), static_cast<u32>(BRC_PATCH));

		string_t sdk_paths_content = "# Breach Local SDK Paths (Auto-generated by Breach Editor - do not commit)\n\n";
		sdk_paths_content += "engine_version = " + string_t(version_buf) + "\n";
		sdk_paths_content += "build_id = " + string_t(BRC_BUILD) + "\n";
		sdk_paths_content += "configuration = " + string_t(BRC_CONFIGURATION) + "\n";
		sdk_paths_content += "sdk_root = " + abs_sdk_path + "\n";
		sdk_paths_content += "engine_include_and_sources = " + abs_sdk_path + "include/brc/\n";
		sdk_paths_content += "engine_shaders = " + abs_assets_path + "shaders/\n";
		sdk_paths_content += "project_shader_includes = " + abs_intermediate_path + "Shaders/\n";
		sdk_paths_content += "cmake_exe = " + abs_cmake_path + "\n";
		sdk_paths_content += "mcp_exe = " + abs_mcp_exe + "\n";
		sdk_paths_content += "plugin_build_dir = " + build_path + "\n";
		sdk_paths_content += "plugin_build_log = " + build_path + "build.log\n";
		sdk_paths_content += "plugin_generation_log = " + build_path + "generation.log\n";

		const string_t agent_dir		  = intermediate_path + "Agents/";
		const string_t agent_sig_path	  = agent_dir + "sync_signature.txt";
		const string_t agent_entry		  = agent_dir + "index.md";
		const string_t sdk_paths_file	  = agent_dir + "sdk_paths.txt";
		const string_t agent_hash_path	  = sdk_agent_dir + "content_hash.txt";
		const string_t agent_content_hash = file_system_t::exists(agent_hash_path.c_str()) ? file_system_t::read_file_as_string(agent_hash_path.c_str()) : "";
		const string_t agent_signature	  = "agent-docs-v4\n" + agent_content_hash + sdk_paths_content;

		if (file_system_t::exists(agent_sig_path.c_str()))
		{
			const bool current = file_system_t::read_file_as_string(agent_sig_path.c_str()) == agent_signature;

			if (current && file_system_t::exists(agent_entry.c_str()) && file_system_t::exists(sdk_paths_file.c_str()))
				return;

			if (!file_system_t::delete_file(agent_sig_path.c_str()))
			{
				BRC_WARN("could not invalidate agent sync signature {0}", agent_sig_path);
				return;
			}
		}

		for (const char* folder : {"rules/", "guides/"})
		{
			const string_t path = agent_dir + folder;

			if (file_system_t::is_directory(path.c_str()) && !file_system_t::delete_directory(path.c_str()))
				return;
		}

		if (!file_system_t::ensure_directory(agent_dir.c_str()))
		{
			BRC_WARN("could not create agent docs directory at {0}", agent_dir);
			return;
		}

		vector_t<string_t> files = {};
		file_system_t::get_files_recursive(sdk_agent_dir.c_str(), files);

		for (const string_t& src_file : files)
		{
			const string_t rel = file_system_t::get_relative(sdk_agent_dir.c_str(), src_file.c_str());

			if (rel == "content_hash.txt")
				continue;

			const string_t dst_file	  = agent_dir + rel;
			const string_t dst_parent = file_system_t::get_directory_of_file(dst_file.c_str());

			if (!dst_parent.empty() && !file_system_t::ensure_directory(dst_parent.c_str()))
			{
				BRC_WARN("could not create agent docs subdirectory {0}", dst_parent);
				return;
			}

			if (!file_system_t::copy_file(src_file.c_str(), dst_file.c_str()))
			{
				BRC_WARN("could not copy agent doc {0} to {1}", src_file, dst_file);
				return;
			}
		}

		if (!serializer_t::write_to_file(sdk_paths_file.c_str(), sdk_paths_content))
		{
			BRC_WARN("could not write agent SDK paths file {0}", sdk_paths_file);
			return;
		}

		if (!serializer_t::write_to_file(agent_sig_path.c_str(), agent_signature))
			BRC_WARN("could not write agent sync signature {0}", agent_sig_path);
	}
}
