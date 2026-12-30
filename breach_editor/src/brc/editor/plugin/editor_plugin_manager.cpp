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
#include "editor/plugin/editor_plugin_manager.hpp"
#include "editor/assets/editor_asset_manager.hpp"
#include "editor/editor_app.hpp"
#include "editor/editor_file_watch_controller.hpp"
#include "editor/editor_project.hpp"
#include "editor/editor_surface_controller.hpp"
#include "editor/editor_world_controller.hpp"
#include "editor/editor_layout.hpp"
#include "editor/ui/panels/editor_panel_inspector.hpp"
#include "editor/ui/panels/editor_panel_registry.hpp"
#include "editor/ui/panels/editor_panel_types.hpp"
#include "editor/ui/panels/editor_primary_base.hpp"
#include "editor/ui/panels/editor_secondary_base.hpp"
#include "editor/ui/editor_action_menu_controller.hpp"

#include <brc/core/common/hashing.hpp>
#include <brc/core/data/string_util.hpp>
#include <brc/core/io/assert.hpp>
#include <brc/core/io/file_system.hpp>
#include <brc/core/io/log.hpp>
#include <brc/core/platform/common_window.hpp>
#include <brc/core/platform/process.hpp>
#include <brc/core/platform/time.hpp>
#include <brc/core/reflection/plugin_type_schema.hpp>
#include <brc/core/vendor/nhlohmann/json.hpp>

namespace brc
{
#define PLUGIN_RETRY_INTERVAL_US 250000
#define PLUGIN_RETRY_TIMEOUT_US	 5000000

	namespace
	{
		u64 hash_plugin_path(const char* path)
		{
			string_t normalized = file_system_t::get_absolute_path(path);
			string_util::to_lower(normalized);
			return hashing_t::hash_u64(normalized.c_str(), normalized.size());
		}
	}

	void editor_plugin_manager_t::init(const editor_project_runtime_t& project)
	{
		BRC_ASSERT(!game_plugin_runtime_t::get().is_loaded() && _work.is_null());

		_build_directory   = project.plugin_intermediate_path;
		_output_game_dll   = file_system_t::get_absolute_path((project.plugin_library_path + BRC_CONFIGURATION + "/" + project.name + plugin_compiler_t::get_shared_library_extension()).c_str());
		_shadow_directory  = project.plugin_intermediate_path + "Loaded/";
		_output_path_id	   = hash_plugin_path(_output_game_dll.c_str());
		_observed_stamp	   = {};
		_compile_result	   = {};
		_stage_result	   = {};
		_ide_session	   = {};
		_debugger_session  = {};
		_debugger_attached = false;
		_diagnostics.resize(0);
		_state			   = state_e::startup;
		_rebuild_pending   = false;
		_stopping		   = false;
		_reload_pending	   = false;
		_force_reload	   = false;
		_error_pending	   = false;
		_modal_open		   = false;
		_retry_time_us	   = 0;
		_retry_deadline_us = 0;
	}

	void editor_plugin_manager_t::prepare_startup(editor_work_context_t& context)
	{
		editor_project_t& project = editor_project_t::get();
		project.prepare_plugin_workspace();
		_startup_binary = file_system_t::exists(_output_game_dll.c_str());

		if (!_startup_binary)
		{
			context.set_progress(0.1f, "Generating C++ project");

			if (!project.ensure_plugin_project(_stage_result.diagnostics))
				return;

			context.set_progress(0.4f, "Building game plugin for the current plugin API and ABI");
			_compile_result = plugin_compiler_t::compile(_build_directory.c_str(), _output_game_dll.c_str(), BRC_CONFIGURATION);

			if (!_compile_result.success)
			{
				_stage_result.diagnostics = _compile_result.diagnostics;
				return;
			}
		}

		context.set_progress(0.9f, "Preparing game plugin");
		_stage_result = plugin_compiler_t::stage(_output_game_dll.c_str(), _shadow_directory.c_str(), {});
	}

	void editor_plugin_manager_t::complete_startup()
	{
		_state = state_e::idle;

		if (_stopping)
			return;

		if (_stage_result.state == plugin_stage_state_e::ready)
			activate_staged_module();
		else if (_stage_result.state == plugin_stage_state_e::retry)
			_reload_pending = true;
		else
		{
			_diagnostics   = _stage_result.diagnostics;
			_error_pending = true;
			BRC_ERR("{0}", _diagnostics);
		}
	}

	void editor_plugin_manager_t::begin_shutdown()
	{
		_stopping		= true;
		_reload_pending = false;
	}

	void editor_plugin_manager_t::uninit()
	{
		BRC_ASSERT(_work.is_null());

		editor_asset_manager_t::get().get_importer().flush();

		game_plugin_runtime_t& plugin = game_plugin_runtime_t::get();

		if (plugin.is_staged())
		{
			const bool discarded = plugin.discard_staged(_diagnostics);

			if (!discarded)
			{
				BRC_ERR("{0}", _diagnostics);
				return;
			}
		}

		if (!plugin.get_path().empty())
		{
			const bool unloaded = plugin.unload(_diagnostics);

			if (!unloaded)
				BRC_ERR("{0}", _diagnostics);
		}

		_state			   = state_e::idle;
		_ide_session	   = {};
		_debugger_session  = {};
		_debugger_attached = false;
		_error_pending	   = false;
		_modal_open		   = false;
	}

	bool editor_plugin_manager_t::is_operation_allowed() const
	{
		if (_stopping || _state != state_e::idle || !editor_world_controller_t::is_initialized() || editor_surface_controller_t::get().is_any_modal_active())
			return false;

		const editor_world_controller_t& worlds		= editor_world_controller_t::get();
		const editor_world_handle_t		 main_world = worlds.get_main_world_handle();

		if (main_world.is_null())
			return true;

		const editor_play_session_t& session = worlds.get_play_session();

		return !session.is_playing() && !session.is_play_requested();
	}

	void editor_plugin_manager_t::compile_project()
	{
		if (!is_operation_allowed())
			return;

		_startup_binary	   = false;
		_force_reload	   = true;
		_retry_deadline_us = 0;
		start_work(state_e::compiling);
	}

	void editor_plugin_manager_t::reload_project()
	{
		if (!is_operation_allowed())
			return;

		_reload_pending	   = true;
		_force_reload	   = true;
		_retry_time_us	   = 0;
		_retry_deadline_us = 0;
	}

	void editor_plugin_manager_t::open_project()
	{
		if (_stopping || !is_idle())
			return;

		start_work(state_e::opening_ide);
	}

	bool editor_plugin_manager_t::resolve_solution_path()
	{
		if (!editor_project_t::get().ensure_plugin_project(_diagnostics))
			return false;

		const string_t& project_name = editor_project_t::get()._runtime.name;

#ifdef BRC_PLATFORM_OSX
		_solution_path = _build_directory + project_name + ".xcodeproj";

		if (!file_system_t::is_directory(_solution_path.c_str()))
		{
			_diagnostics = "Could not find the Xcode project in " + _build_directory + ". Recompile C++ Project to regenerate it.";
			BRC_ERR("{0}", _diagnostics);
			return false;
		}
#else
		_solution_path = _build_directory + project_name + ".slnx";

		if (!file_system_t::exists(_solution_path.c_str()))
			_solution_path = _build_directory + project_name + ".sln";

		if (!file_system_t::exists(_solution_path.c_str()))
		{
			_diagnostics = "Could not find the C++ solution in " + _build_directory + ". Recompile C++ Project to regenerate it.";
			BRC_ERR("{0}", _diagnostics);
			return false;
		}
#endif

		return true;
	}

	void editor_plugin_manager_t::set_debugging(bool enabled)
	{
		if (_stopping || !is_idle())
			return;

		if (enabled)
		{
			_opened_ide_session = {};
			start_work(state_e::attaching_debugger);
		}
		else if (_debugger_attached)
			start_work(state_e::detaching_debugger);
	}

	void editor_plugin_manager_t::process_file_changes(span_t<const editor_file_change_t> changes)
	{
		for (const editor_file_change_t& change : changes)
		{
			if (change.root != editor_file_watch_root_e::plugin || (change.path_id != _output_path_id && change.path_id != NULL_SID))
				continue;

			_reload_pending	   = true;
			_retry_time_us	   = 0;
			_retry_deadline_us = 0;
		}
	}

	void editor_plugin_manager_t::tick()
	{
		if (_stopping)
			return;

		if (_debugger_attached && is_idle())
			_debugger_attached = process_t::is_debugger_present();

		editor_modal_controller_t& modal = *editor_surface_controller_t::get().get_main_surface().modal_controller;

		if (!_work.is_null())
		{
			editor_app_t::get().get_work_controller().get_work_status(_work, _work_status);
			_progress_modal.set_progress(_work_status.progress);

			if (_displayed_status != _work_status.text)
			{
				_displayed_status = _work_status.text;
				modal.set_body_text(_displayed_status.c_str());
			}

			return;
		}

		if (modal.is_visible())
			return;

		if (_error_pending)
		{
			const editor_modal_button_desc_t buttons[] = {{.text = "Close"}};

			modal.request_modal({
				.title			  = "C++ Project Failed",
				.description	  = _diagnostics.c_str(),
				.buttons		  = buttons,
				.button_count	  = static_cast<u16>(std::size(buttons)),
				.severity		  = editor_modal_severity_e::error,
				.show_copy_button = true,
			});

			_error_pending = false;
			return;
		}

		if (_rebuild_pending)
		{
			compile_project();
			return;
		}

		if (_reload_pending && time_t::get_cpu_microseconds() >= _retry_time_us && is_operation_allowed())
			start_work(state_e::staging);
	}

	void editor_plugin_manager_t::start_work(state_e operation)
	{
		BRC_ASSERT(_work.is_null());

		editor_modal_controller_t& modal = *editor_surface_controller_t::get().get_main_surface().modal_controller;

		if (modal.is_visible())
			return;

		_compile_result		  = {};
		_stage_result		  = {};
		_stage_previous_stamp = _force_reload ? plugin_binary_stamp_t{} : _observed_stamp;
		_error_pending		  = false;
		_state				  = operation;

		if (operation == state_e::compiling || operation == state_e::staging)
			_reload_pending = false;

		_progress_modal.set_progress(0.05f);
#ifdef BRC_PLATFORM_OSX
		_displayed_status = operation == state_e::opening_ide ? "Opening the C++ project in Xcode" : operation == state_e::compiling ? "Building the C++ project" : "Preparing game plugin";
		const char* title = operation == state_e::opening_ide ? "Opening Xcode" : operation == state_e::compiling ? "Compiling C++ Project" : "Reloading C++ Project";

		if (operation == state_e::attaching_debugger)
		{
			_displayed_status = "Attaching the Xcode debugger";
			title			  = "Attaching Debugger";
		}
		else if (operation == state_e::detaching_debugger)
		{
			_displayed_status = "Detaching the Xcode debugger";
			title			  = "Stopping Debugger";
		}
#else
		_displayed_status = operation == state_e::opening_ide ? "Opening the C++ solution in Visual Studio" : operation == state_e::compiling ? "Building the C++ project" : "Preparing game DLL";
		const char* title = operation == state_e::opening_ide ? "Opening Visual Studio" : operation == state_e::compiling ? "Compiling C++ Project" : "Reloading C++ Project";

		if (operation == state_e::attaching_debugger)
		{
			_displayed_status = "Attaching the Visual Studio debugger";
			title			  = "Attaching Debugger";
		}
		else if (operation == state_e::detaching_debugger)
		{
			_displayed_status = "Detaching the Visual Studio debugger";
			title			  = "Stopping Debugger";
		}
#endif

		const editor_modal_content_desc_t content = _progress_modal.get_content_desc();
		modal.request_modal({.title = title, .description = _displayed_status.c_str(), .content = &content});
		_modal_open = true;

		if (_retry_deadline_us == 0 && operation == state_e::staging)
			_retry_deadline_us = time_t::get_cpu_microseconds() + PLUGIN_RETRY_TIMEOUT_US;

		_work = editor_app_t::get().get_work_controller().submit_work({
			.fn =
				[](editor_work_context_t& context, void* user_data) {
					editor_plugin_manager_t& manager = *static_cast<editor_plugin_manager_t*>(user_data);

					if (manager._state == state_e::opening_ide || manager._state == state_e::attaching_debugger)
					{
						context.set_progress(0.05f, "Generating C++ project");

						if (!manager.resolve_solution_path())
							return false;
					}

					if (manager._state == state_e::attaching_debugger)
					{
						const string_t opening_status = string_t("Opening the C++ project in ") + plugin_compiler_t::get_ide_name();
						context.set_progress(0.1f, opening_status.c_str());
						const bool opened = plugin_compiler_t::open_project(manager._solution_path.c_str(), manager._opened_ide_session, manager._diagnostics);

						if (!opened)
							return false;

						const string_t attach_status = string_t("Waiting for ") + plugin_compiler_t::get_ide_name() + " to attach";
						context.set_progress(0.5f, attach_status.c_str());
						return plugin_compiler_t::set_debugging(manager._solution_path.c_str(), manager._opened_ide_session, true, manager._diagnostics);
					}

					if (manager._state == state_e::detaching_debugger)
					{
						const string_t detach_status = string_t("Waiting for ") + plugin_compiler_t::get_ide_name() + " to detach";
						context.set_progress(0.5f, detach_status.c_str());
						return plugin_compiler_t::set_debugging(manager._solution_path.c_str(), manager._debugger_session, false, manager._diagnostics);
					}

					if (manager._state == state_e::opening_ide)
					{
						const string_t open_status = string_t("Waiting for ") + plugin_compiler_t::get_ide_name() + " to open";
						context.set_progress(0.2f, open_status.c_str());
						return plugin_compiler_t::open_project(manager._solution_path.c_str(), manager._opened_ide_session, manager._diagnostics);
					}

					if (manager._state == state_e::compiling)
					{
						context.set_progress(0.1f, "Generating C++ project");

						if (!editor_project_t::get().ensure_plugin_project(manager._compile_result.diagnostics))
							return false;

						context.set_progress(0.3f, "Building C++ project");
						manager._compile_result = plugin_compiler_t::compile(manager._build_directory.c_str(), manager._output_game_dll.c_str(), BRC_CONFIGURATION, manager._rebuild_pending);

						if (!manager._compile_result.success)
							return false;
					}

					context.set_progress(0.9f, "Copying game plugin and symbols");
					manager._stage_result = plugin_compiler_t::stage(manager._output_game_dll.c_str(), manager._shadow_directory.c_str(), manager._stage_previous_stamp);
					return true;
				},
			.completed =
				[](editor_work_handle_t handle, editor_work_state_e state, void* user_data) {
					editor_plugin_manager_t& manager = *static_cast<editor_plugin_manager_t*>(user_data);
					manager.complete_work(state == editor_work_state_e::succeeded);
				},
			.user_data		= this,
			.initial_status = _displayed_status.c_str(),
		});
	}

	void editor_plugin_manager_t::complete_work(bool succeeded)
	{
		const state_e operation = _state;
		_work					= {};
		_state					= state_e::idle;

		if (_modal_open && !editor_surface_controller_t::get().is_empty())
		{
			_progress_modal.set_progress(1.0f);
			editor_surface_controller_t::get().get_main_surface().modal_controller->close_modal();
		}

		_modal_open = false;

		if (_stopping)
			return;

		if (operation == state_e::opening_ide)
		{
			_ide_session   = _opened_ide_session;
			_error_pending = !succeeded;
			return;
		}

		if (operation == state_e::attaching_debugger)
		{
			_ide_session	   = _opened_ide_session;
			_debugger_attached = succeeded;
			_debugger_session  = succeeded ? _opened_ide_session : plugin_ide_session_t{};
			_error_pending	   = !succeeded;
			return;
		}

		if (operation == state_e::detaching_debugger)
		{
			_debugger_attached = !succeeded;
			_error_pending	   = !succeeded;

			if (succeeded)
				_debugger_session = {};

			return;
		}

		if (operation == state_e::compiling)
			_rebuild_pending = false;

		if (succeeded && _retry_deadline_us == 0)
			_retry_deadline_us = time_t::get_cpu_microseconds() + PLUGIN_RETRY_TIMEOUT_US;

		if (!succeeded)
		{
			_observed_stamp = _compile_result.stamp;
			_diagnostics	= _compile_result.diagnostics;
			_error_pending	= true;
			_reload_pending = false;
		}
		else if (_stage_result.state == plugin_stage_state_e::retry && time_t::get_cpu_microseconds() < _retry_deadline_us)
		{
			_reload_pending = true;
			_retry_time_us	= time_t::get_cpu_microseconds() + PLUGIN_RETRY_INTERVAL_US;
			return;
		}
		else if (_stage_result.state == plugin_stage_state_e::ready)
		{
			if (!is_operation_allowed())
			{
				_reload_pending	   = true;
				_retry_deadline_us = 0;
				return;
			}

			activate_staged_module();
		}
		else if (_stage_result.state != plugin_stage_state_e::unchanged)
		{
			_diagnostics   = _stage_result.diagnostics;
			_error_pending = true;
			BRC_ERR("{0}", _diagnostics);
		}

		_force_reload	   = false;
		_retry_deadline_us = 0;
	}

	void editor_plugin_manager_t::activate_staged_module()
	{
		struct panel_reload_entry_t
		{
			nlohmann::json		   data				 = nlohmann::json::object();
			vector_t<sid_t>		   leaf_siblings	 = {};
			vector_t<sid_t>		   subtree_neighbors = {};
			sid_t				   type_id			 = NULL_SID;
			sid_t				   instance_id		 = 0;
			sid_t				   sub_item_id		 = 0;
			f32					   split_value		 = 0.5f;
			surface_handle_t	   surface			 = {};
			dock_split_direction_e split_direction	 = dock_split_direction_e::horizontal;
			bool				   has_parent_split	 = false;
			bool				   was_negative		 = false;
			bool				   was_active		 = false;
		};

		struct surface_reload_snapshot_t
		{
			nlohmann::json	 dock_layout = nlohmann::json::object();
			surface_handle_t handle		 = {};
			bool			 is_primary	 = false;
		};

		game_plugin_runtime_t&		 plugin	  = game_plugin_runtime_t::get();
		editor_surface_controller_t& surfaces = editor_surface_controller_t::get();

		editor_asset_manager_t::get().get_importer().flush();
		editor_app_t::get().stop_render();

		vector_t<editor_panel_inspector_t*> inspectors		  = {};
		vector_t<surface_reload_snapshot_t> surface_snapshots = {};
		vector_t<panel_reload_entry_t>		panel_snapshots	  = {};

		for (editor_surface_t& surface : surfaces)
		{
			if (surface.type != editor_surface_type_e::primary && surface.type != editor_surface_type_e::secondary)
				continue;

			surface.action_menu_controller->close_action_menu();

			const surface_handle_t surface_handle = surfaces.get_surface_handle_by_runtime(*surface.runtime);
			const dock_widget_t&   dock			  = surface.type == editor_surface_type_e::primary ? surface.primary->get_dock_widget() : surface.secondary->get_dock_widget();

			surface_snapshots.push_back({
				.dock_layout = dock.to_json(),
				.handle		 = surface_handle,
				.is_primary	 = surface.type == editor_surface_type_e::primary,
			});

			for (const dock_node_t& node : dock.get_nodes())
			{
				if (node.node_type != dock_node_type_e::leaf)
					continue;

				const sid_t active_tab = node.tab_area.get_active_tab();

				for (editor_panel_t* panel : node.panels)
				{
					if (panel->get_type() == EDITOR_PANEL_TYPE_INSPECTOR)
					{
						editor_panel_inspector_t* inspector = static_cast<editor_panel_inspector_t*>(panel);
						inspector->prepare_component_reload();
						inspectors.push_back(inspector);
					}

					panel_reload_entry_t entry = {};
					entry.surface			   = surface_handle;
					entry.type_id			   = panel->get_type();
					entry.instance_id		   = panel->get_instance_id();
					entry.sub_item_id		   = panel->get_sub_item_id();
					entry.was_active		   = panel->get_instance_id() == active_tab;
					panel->serialize(entry.data);

					for (const editor_panel_t* sibling : node.panels)
					{
						if (sibling != panel)
							entry.leaf_siblings.push_back(sibling->get_instance_id());
					}

					entry.has_parent_split = dock.find_panel_parent_split(panel->get_instance_id(), entry.split_direction, entry.was_negative, entry.split_value, entry.subtree_neighbors);
					panel_snapshots.push_back(std::move(entry));
				}
			}
		}

		const game_plugin_stage_result_e result	 = plugin.stage(_stage_result.game_path.c_str(), game_plugin_target_e::editor, _diagnostics);
		const bool						 rebuild = result == game_plugin_stage_result_e::incompatible && _startup_binary;
		_startup_binary							 = false;
		bool ready								 = result == game_plugin_stage_result_e::ready;

		if (ready)
		{
			ready = plugin.activate_staged(_diagnostics, [](const plugin_type_schema_t& previous, const plugin_type_schema_t& current, const plugin_type_schema_delta_t& delta) {
				if (editor_world_controller_t::is_initialized())
					editor_world_controller_t::get().apply_plugin_type_schema(previous, current, delta);
			});
		}

		if (ready)
		{
			_observed_stamp = _stage_result.stamp;
			editor_asset_manager_t::get().cook_pending_custom_shaders();

			// restore surfaces that became empty during plugin unload
			for (const surface_reload_snapshot_t& snap : surface_snapshots)
			{
				editor_surface_t& surface = surfaces.get_surface(snap.handle);
				dock_widget_t&	  dock	  = snap.is_primary ? surface.primary->get_dock_widget() : surface.secondary->get_dock_widget();

				if (!dock.is_empty())
					continue;

				const bool restored = dock.from_json(snap.dock_layout);

				if (restored && !snap.is_primary)
				{
					surface.runtime->remove_flag(window_runtime_flags_e::close_requested);
					dock.remember_window_size();
				}
				else if (!restored && snap.is_primary)
					editor_layout_t::load_surface_default_layout(surface);
			}

			// restore panels closed from surfaces that remained non-empty
			const editor_panel_registry_t& registry = editor_panel_registry_t::get();

			for (const panel_reload_entry_t& entry : panel_snapshots)
			{
				const editor_panel_descriptor_t* desc = registry.find_descriptor(entry.type_id);

				if (desc == nullptr)
					continue;

				editor_surface_t& surface = surfaces.get_surface(entry.surface);
				dock_widget_t&	  dock	  = surface.type == editor_surface_type_e::primary ? surface.primary->get_dock_widget() : surface.secondary->get_dock_widget();

				if (dock.find_panel_by_instance(entry.instance_id) != nullptr)
					continue;

				if (!desc->allows_multiple_instances && surfaces.find_panel(entry.type_id) != nullptr)
					continue;

				editor_panel_t* panel = registry.create_panel(entry.type_id);

				if (panel == nullptr)
					continue;

				panel->set_instance_id(entry.instance_id);
				panel->set_sub_item_id(entry.sub_item_id);
				panel->deserialize(entry.data);

				bool placed = false;

				for (sid_t sibling_id : entry.leaf_siblings)
				{
					if (dock.dock_node_add_panel_to_sibling_leaf(sibling_id, panel, entry.was_active))
					{
						placed = true;
						break;
					}
				}

				if (!placed && entry.has_parent_split)
				{
					for (sid_t neighbor_id : entry.subtree_neighbors)
					{
						if (dock.dock_node_split_sibling_leaf(neighbor_id, entry.split_direction, entry.was_negative, entry.split_value, panel))
						{
							placed = true;
							break;
						}
					}
				}

				if (!placed)
					placed = dock.dock_node_add_panel_to_existing_type_leaf(panel);

				if (!placed)
					placed = dock.dock_node_add_panel_to_any_leaf(panel);

				if (!placed)
					registry.destroy_panel(panel);
			}
		}
		else if (rebuild)
		{
			BRC_INFO("rebuilding incompatible game plugin: {0}", _diagnostics);
			_rebuild_pending = true;
		}
		else
		{
			_observed_stamp = _stage_result.stamp;
			_error_pending	= true;

			if (plugin.is_staged())
			{
				string_t   discard_diagnostics = {};
				const bool discarded		   = plugin.discard_staged(discard_diagnostics);

				if (!discarded)
					_diagnostics += "\n" + discard_diagnostics;
			}

			BRC_ERR("{0}", _diagnostics);
		}

		for (editor_panel_inspector_t* inspector : inspectors)
			inspector->refresh_display();
	}
}
