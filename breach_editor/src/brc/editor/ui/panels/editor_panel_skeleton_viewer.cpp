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

#include "editor/ui/panels/editor_panel_skeleton_viewer.hpp"
#include "editor/assets/editor_asset_builtin_types.hpp"
#include "editor/assets/editor_asset_io.hpp"
#include "editor/assets/editor_asset_manager.hpp"
#include "editor/commands/editor_command_skeleton.hpp"
#include "editor/editor_command_system.hpp"
#include "editor/editor_input_util.hpp"
#include "editor/editor_surface_controller.hpp"
#include "editor/editor_world_controller.hpp"
#include "editor/ui/editor_action_menu_controller.hpp"
#include "editor/ui/editor_popup_controller.hpp"
#include "editor/ui/editor_text_rasterization.hpp"
#include "editor/ui/editor_tooltip_controller.hpp"
#include "editor/ui/panels/editor_theme.hpp"
#include "editor/ui/widgets/editor_widgets_icons.hpp"
#include "editor/ui/widgets/editor_widgets_misc.hpp"
#include "editor/world/editor_world.hpp"
#include "editor/world/editor_world_util.hpp"

#include <brc/core/common/hashing.hpp>
#include <brc/core/data/frame_vector.hpp>
#include <brc/core/input/input_mappings.hpp>
#include <brc/core/platform/common_window.hpp>
#include <brc/core/platform/process.hpp>
#include <brc/core/io/assert.hpp>
#include <brc/core/io/log.hpp>
#include <brc/core/math/math.hpp>
#include <brc/core/math/rectf.hpp>
#include <brc/core/reflection/reflection_registry.hpp>
#include <brc/core/runtime/resources/animation.hpp>
#include <brc/core/runtime/resources/mesh.hpp>
#include <brc/core/runtime/resources/mesh_def.hpp>
#include <brc/core/runtime/resources/resource_manager.hpp>
#include <brc/core/runtime/resources/skeleton.hpp>
#include <brc/core/runtime/ui/ui_context.hpp>
#include <brc/core/runtime/world/ecs.hpp>
#include <brc/core/runtime/world/engine_components.hpp>
#include <brc/core/runtime/world/system_components.hpp>
#include <brc/core/runtime/world/world.hpp>
#include <brc/core/runtime/world/world_debug_draw.hpp>
#include <brc/core/runtime/world/world_init_config.hpp>
#include <brc/core/vendor/nhlohmann/json.hpp>

namespace brc
{
#define SKELETON_VIEWER_ADD_SLOT	   1
#define SKELETON_VIEWER_DUPLICATE_SLOT 2
#define SKELETON_VIEWER_DELETE_SLOT	   3
#define SKELETON_VIEWER_RENAME_SLOT	   4

#define SKELETON_VIEWER_PANE_SPLIT_MIN				0.45f
#define SKELETON_VIEWER_PANE_SPLIT_MAX				0.85f
#define SKELETON_VIEWER_SPLIT_BORDER_THICKNESS_MULT 2.0f

	editor_panel_skeleton_viewer_t::editor_panel_skeleton_viewer_t()
	{
		set_type(EDITOR_PANEL_TYPE_SKELETON_VIEWER);
		refresh_title();
		set_icon(ICON_ANIMATION);
	}

	editor_panel_skeleton_viewer_t::~editor_panel_skeleton_viewer_t() = default;

	void editor_panel_skeleton_viewer_t::serialize(nlohmann::json& j) const
	{
		j				   = nlohmann::json::object();
		j["skeleton_guid"] = _skeleton_guid;
		j["asset_name"]	   = _asset_name;
		j["pane_split"]	   = _pane_split;
	}

	void editor_panel_skeleton_viewer_t::deserialize(const nlohmann::json& j)
	{
		_skeleton_guid = j.value<sid_t>("skeleton_guid", 0);
		set_sub_item_id(_skeleton_guid);
		_asset_name = j.value<string_t>("asset_name", {});
		_pane_split = math::clamp(j.value<f32>("pane_split", _pane_split), SKELETON_VIEWER_PANE_SPLIT_MIN, SKELETON_VIEWER_PANE_SPLIT_MAX);
		refresh_title(_asset_name.c_str(), "S: ");
	}

	void editor_panel_skeleton_viewer_t::init(ui::ui_context_t& ui, ui::widget_id_t parent)
	{
		editor_panel_t::init(ui, parent);

		_asset_action_listener = editor_asset_manager_t::get().get_operations().add_action_listener(on_assets_action, this);

		ui::layout_tree_t&	  tree	= ui.get_tree();
		ui::paint_layer_t&	  paint = ui.get_paint();
		const editor_theme_t& theme = editor_theme_t::get();

		ui::layout_in_t& root_in = tree.in(_root);
		root_in.flow			 = ui::flow_e::row;
		root_in.child_spacing	 = 0.0f;

		_left_pane = ui.allocate_widget();
		ui.set_widget_debug_name(_left_pane, "skeleton_viewer_left_pane");
		tree.attach(_root, _left_pane);

		ui::layout_in_t& left_in = tree.in(_left_pane);
		left_in.flow			 = ui::flow_e::none;
		left_in.size_mode_x		 = ui::axis_mode_e::parent_relative;
		left_in.size_mode_y		 = ui::axis_mode_e::parent_relative;
		left_in.size_value		 = {_pane_split, 1.0f};
		left_in.child_clip_mode	 = ui::clip_mode_e::scissor_rect;

		ui::vg_rect_paint_t left_rect = {};
		left_rect.fill_color_a		  = theme.color_frame;
		left_rect.fill_color_b		  = theme.color_frame;
		paint.set_rect(_left_pane, left_rect);

		_world_view.init(ui, _left_pane, [](const vec2f_t& pos, void* data) { static_cast<editor_panel_skeleton_viewer_t*>(data)->pick_mask_joint(pos); }, this);

		editor_split_border_t::config_t split_config = {};
		split_config.direction						 = editor_split_border_direction_e::horizontal;
		split_config.on_drag						 = on_split_border_drag;
		split_config.user_data						 = this;
		_split_border.init(ui, _root, split_config);

		ui::layout_in_t& border_in = tree.in(_split_border.get_root());
		border_in.size_mode_x	   = ui::axis_mode_e::fixed;
		border_in.size_mode_y	   = ui::axis_mode_e::parent_relative;
		border_in.size_value	   = {theme.border_thickness * SKELETON_VIEWER_SPLIT_BORDER_THICKNESS_MULT, 1.0f};

		_right_pane = ui.allocate_widget();
		ui.set_widget_debug_name(_right_pane, "skeleton_viewer_right_pane");
		tree.attach(_root, _right_pane);

		ui::layout_in_t& right_in = tree.in(_right_pane);
		right_in.flags |= ui::wf_input | ui::wf_scroll_y;
		right_in.child_clip_mode = ui::clip_mode_e::scissor_rect;
		right_in.size_mode_x	 = ui::axis_mode_e::fill;
		right_in.size_mode_y	 = ui::axis_mode_e::parent_relative;
		right_in.size_value		 = {1.0f, 1.0f};

		_right_content = ui.allocate_widget();
		ui.set_widget_debug_name(_right_content, "skeleton_viewer_right_content");
		tree.attach(_right_pane, _right_content);
		tree.draw_order(_right_content) = tree.draw_order(_right_pane) + 1;

		ui::layout_in_t& right_content_in = tree.in(_right_content);
		right_content_in.flow			  = ui::flow_e::column;
		right_content_in.child_spacing	  = theme.item_spacing;
		right_content_in.child_margins	  = {theme.margin_vertical, 0.0f, theme.margin_vertical, 0.0f};
		right_content_in.size_mode_x	  = ui::axis_mode_e::parent_relative;
		right_content_in.size_mode_y	  = ui::axis_mode_e::sum_children;
		right_content_in.size_value		  = {1.0f, 1.0f};

		_right_scrollbar.init(ui, {.target = _right_pane, .axes = editor_scrollbar_axis_y});

		_skeleton_fold.init(ui, _right_content, {.label = "Skeleton", .folded = false});
		const ui::widget_id_t skeleton_body	 = _skeleton_fold.get_body();
		tree.in(skeleton_body).child_spacing = 0.0f;

		_joint_count_value = append_property_value_row("Joints");
		_root_joint_value  = append_property_value_row("Root Joint");

		const editor_property_row_t	 motion_row = editor_misc_widgets_t::make_property_row_with_label(ui, skeleton_body, "Motion Joint");
		const editor_dropdown_item_t automatic_motion_joint{.text = "Automatic (Root Joint)", .value = UINT16_MAX};

		_motion_joint.init(ui,
						   motion_row.right,
						   {
							   .items = &automatic_motion_joint,
							   .selected =
								   [](void* user_data) {
									   const skeleton_def_t& skeleton = static_cast<editor_panel_skeleton_viewer_t*>(user_data)->_skeleton;

									   return static_cast<u16>(skeleton.motion_joint_index == SKELETON_JOINT_NO_PARENT ? UINT16_MAX : skeleton.motion_joint_index);
								   },
							   .pressed	   = on_motion_joint_pressed,
							   .user_data  = this,
							   .item_count = 1,
							   .width	   = editor_dropdown_width_e::parent_relative,
							   .pos_y	   = editor_dropdown_pos_y_e::center,
						   });
		refresh_motion_joint();

		const editor_property_row_t in_place_row   = editor_misc_widgets_t::make_property_row_with_label(ui, skeleton_body, "In Place");
		u8*							in_place_field = reinterpret_cast<u8*>(&_in_place);

		_in_place_checkbox.init(ui,
								in_place_row.right,
								{
									.field	   = {.fields = {.data = &in_place_field, .size = 1}, .field_size = sizeof(_in_place)},
									.callbacks = {.edited = on_in_place_edited, .user_data = this},
								});

		const editor_property_row_t preview_mesh_row   = editor_misc_widgets_t::make_property_row_with_label(ui, skeleton_body, "Preview Mesh");
		u64*						preview_mesh_field = &_preview_mesh;

		_preview_mesh_reference.init(ui,
									 preview_mesh_row.right,
									 {
										 .callbacks =
											 {
												 .edited	= on_preview_mesh_edited,
												 .user_data = this,
											 },
										 .fields	 = {.data = &preview_mesh_field, .size = 1},
										 .asset_type = "mesh"_hs,
									 });

		ui::layout_in_t& preview_mesh_in = tree.in(_preview_mesh_reference.get_root());
		preview_mesh_in.size_mode_x		 = ui::axis_mode_e::fill;
		preview_mesh_in.pos_mode_y		 = ui::pos_mode_e::relative_in_parent;
		preview_mesh_in.pos_value.y		 = 0.5f;
		preview_mesh_in.anchor_y		 = ui::anchor_e::center;

		const editor_property_row_t preview_animation_row	= editor_misc_widgets_t::make_property_row_with_label(ui, skeleton_body, "Preview Animation");
		u64*						preview_animation_field = &_preview_animation;

		_preview_animation_reference.init(ui,
										  preview_animation_row.right,
										  {
											  .callbacks  = {.edited = on_preview_animation_edited, .user_data = this},
											  .fields	  = {.data = &preview_animation_field, .size = 1},
											  .asset_type = "animation"_hs,
										  });

		ui::layout_in_t& preview_animation_in = tree.in(_preview_animation_reference.get_root());
		preview_animation_in.size_mode_x	  = ui::axis_mode_e::fill;
		preview_animation_in.pos_mode_y		  = ui::pos_mode_e::relative_in_parent;
		preview_animation_in.pos_value.y	  = 0.5f;
		preview_animation_in.anchor_y		  = ui::anchor_e::center;

		const editor_property_row_t	 mask_row = editor_misc_widgets_t::make_property_row_with_label(ui, skeleton_body, "Preview Mask");
		const editor_dropdown_item_t no_mask{.text = "None (all joints)", .value = UINT16_MAX};

		_preview_mask_dropdown.init(ui,
									mask_row.right,
									{
										.items	  = &no_mask,
										.selected = [](void* data) { return static_cast<u16>(static_cast<editor_panel_skeleton_viewer_t*>(data)->_preview_mask); },
										.pressed =
											[](u16 value, void* data) {
												auto& viewer		 = *static_cast<editor_panel_skeleton_viewer_t*>(data);
												viewer._preview_mask = value == UINT16_MAX ? UINT32_MAX : value;
												viewer.update_animation_player(false);
											},
										.user_data	= this,
										.item_count = 1,
										.width		= editor_dropdown_width_e::parent_relative,
										.pos_y		= editor_dropdown_pos_y_e::center,
									});

		init_animation_controls();
		editor_misc_widgets_t::apply_alternating_row_backgrounds(ui, skeleton_body);

		_masks_fold.init(ui, _right_content, {.label = "Animation Masks", .badge = "0", .folded = false, .badge_pill = false});
		const ui::widget_id_t masks_body	= _masks_fold.get_body();
		ui::layout_in_t&	  masks_body_in = tree.in(masks_body);
		masks_body_in.child_spacing			= theme.item_spacing;
		masks_body_in.child_margins			= {theme.margin_vertical, theme.margin_horizontal, theme.margin_vertical, theme.margin_horizontal};

		_make_mask_button.init(ui, masks_body, {.text = "+ New Mask", .style = editor_widget_button_style_e::accent_subtle});
		ui.get_input().set_listener(_make_mask_button.get_root(), {.on_click = on_mask_control, .user_data = this});

		_mask_list = ui.allocate_widget();
		ui.set_widget_debug_name(_mask_list, "skeleton_masks");
		tree.attach(masks_body, _mask_list);

		ui::layout_in_t& masks_in = tree.in(_mask_list);
		masks_in.size_mode_x	  = ui::axis_mode_e::parent_relative;
		masks_in.size_mode_y	  = ui::axis_mode_e::sum_children;
		masks_in.size_value		  = {1.0f, 1.0f};
		masks_in.flow			  = ui::flow_e::column;
		masks_in.child_spacing	  = 0.0f;
		masks_in.child_margins	  = {0.0f, 0.0f, 0.0f, 0.0f};

		_slot_fold.init(ui, _right_content, {.label = "Selected Slot", .folded = false});
		tree.in(_slot_fold.get_body()).child_spacing = 0.0f;
		init_slot_fields();

		_hierarchy_fold.init(ui, _right_content, {.label = "Hierarchy", .folded = false});
		tree.in(_hierarchy_fold.get_body()).child_spacing = theme.item_spacing;
		_mask_toolbar									  = ui.allocate_widget();
		tree.attach(_hierarchy_fold.get_body(), _mask_toolbar);

		ui::layout_in_t& toolbar = tree.in(_mask_toolbar);
		toolbar.flow			 = ui::flow_e::row;
		toolbar.size_mode_x		 = ui::axis_mode_e::parent_relative;
		toolbar.size_mode_y		 = ui::axis_mode_e::fixed;
		toolbar.size_value		 = {1.0f, theme.item_spacing + theme.action_button_height};
		toolbar.child_spacing	 = theme.item_spacing;
		toolbar.child_margins	 = {theme.item_spacing, theme.margin_horizontal, 0.0f, theme.margin_horizontal};

		const char* labels[] = {"Clear", "Invert", "Done"};

		for (u32 i = 0; i < std::size(_mask_controls); ++i)
		{
			_mask_controls[i].init(ui,
								   _mask_toolbar,
								   {
									   .text   = labels[i],
									   .height = theme.action_button_height,
									   .style  = i == 2 ? editor_widget_button_style_e::accent_subtle : editor_widget_button_style_e::normal,
								   });

			tree.in(_mask_controls[i].get_root()).size_mode_x = ui::axis_mode_e::fill;
			ui.get_input().set_listener(_mask_controls[i].get_root(), {.on_click = on_mask_control, .user_data = this});
		}

		_mask_hint = editor_misc_widgets_t::make_notice_box(ui, _hierarchy_fold.get_body(), "Checked = included. Alt-click for one joint.", editor_notice_severity_e::info).root;
		tree.in(_mask_hint).flags |= ui::wf_input;
		editor_tooltip_controller_t::find(ui)->set_tooltip(_mask_hint, {.text = "Checked joints receive animation. A dash means some joints in the branch are included. Click a bone in the viewport to toggle it."});
		tree.set_visible(_mask_toolbar, false);
		tree.set_visible(_mask_hint, false);
		init_joint_hierarchy();

		create_preview_world();

		if (_skeleton_guid != 0)
			set_skeleton(_skeleton_guid, _asset_name.c_str());
		else
		{
			update_preview_environment();
			refresh_info();
			refresh_joint_hierarchy();
		}

		apply_pane_split();
	}

	void editor_panel_skeleton_viewer_t::uninit()
	{
		if (_rename_slot_index != UINT32_MAX || _mask_name_edit_active)
		{
			editor_popup_controller_t::find(*_ui)->close_popup();
			_rename_slot_index	   = UINT32_MAX;
			_mask_name_edit_active = false;
		}

		if (_row_menu_open)
			editor_action_menu_controller_t::find(*_ui)->close_action_menu();

		editor_world_controller_t::get().get_editor_world(_world)->set_gizmo_callbacks({});
		editor_command_skeleton_edit_t::cancel(*this);
		editor_command_system_t::get().clear_user_data(this);
		_slot_fields_edit_active = false;
		_selected_mask			 = UINT32_MAX;

		_slot_preview_mesh_reference.uninit();
		_slot_position_field.uninit();
		_slot_preview_scale_field.uninit();
		_slot_rotation_field.uninit();

		editor_asset_manager_t::get().get_operations().remove_action_listener(_asset_action_listener);

		_asset_action_listener = {};
		_right_scrollbar.uninit();
		_preview_mesh_reference.uninit();
		_motion_joint.uninit();
		_in_place_checkbox.uninit();
		_preview_animation_reference.uninit();
		_animation_play_button.uninit();
		_animation_reset_button.uninit();
		editor_tooltip_controller_t::find(*_ui)->clear_tooltip(_mask_hint);
		_preview_mask_dropdown.uninit();
		_preview_slider.uninit();
		_make_mask_button.uninit();

		for (editor_widget_button_t& button : _mask_controls)
			button.uninit();

		clear_mask_items();
		_selected_joints.resize(0);
		_hierarchy_fold.uninit();
		_slot_fold.uninit();
		_masks_fold.uninit();
		_skeleton_fold.uninit();
		_world_view.uninit();
		_split_border.uninit();
		_ui->deallocate_widget(_left_pane);
		_ui->deallocate_widget(_right_pane);
		destroy_preview_world();

		_joint_visual_order.resize(0);
		_joint_rows.resize(0);
		_selected_joint_index	= SKELETON_JOINT_NO_PARENT;
		_selected_slot_index	= UINT32_MAX;
		_joint_list_area		= NULL_WIDGET;
		_joint_selection_anchor = SKELETON_JOINT_NO_PARENT;
		_skeleton				= {};

		editor_panel_t::uninit();
	}

	void editor_panel_skeleton_viewer_t::set_skeleton(sid_t skeleton_guid, const char* asset_name)
	{
		if (!_world.is_null())
			editor_world_controller_t::get().get_editor_world(_world)->cancel_gizmo_action();

		if (_rename_slot_index != UINT32_MAX || _mask_name_edit_active)
		{
			editor_popup_controller_t::find(*_ui)->close_popup();
			_rename_slot_index	   = UINT32_MAX;
			_mask_name_edit_active = false;
		}

		if (_row_menu_open)
			editor_action_menu_controller_t::find(*_ui)->close_action_menu();

		clear_mask_items();
		_preview_mask = UINT32_MAX;
		_selected_joints.resize(0);

		_selected_joint_index = SKELETON_JOINT_NO_PARENT;
		_selected_slot_index  = UINT32_MAX;
		++_slot_generation;

		editor_command_skeleton_edit_t::cancel(*this);
		editor_command_system_t::get().clear_user_data(this);
		_slot_fields_edit_active = false;
		_selected_mask			 = UINT32_MAX;

		_skeleton_guid = skeleton_guid;

		set_sub_item_id(skeleton_guid);
		_asset_name		  = asset_name;
		_skeleton		  = {};
		_root_joint_index = UINT32_MAX;

		if (skeleton_guid != NULL_SID)
			editor_asset_io_t::load_skeleton_def(skeleton_guid, _skeleton);

		_selected_joints.reserve(_skeleton.joints.size());

		_preview_mesh		  = _skeleton.preview_mesh;
		_preview_animation	  = _skeleton.preview_animation;
		_is_animation_playing = false;
		_root_joint_index	  = _skeleton.is_evaluation_order_valid() ? _skeleton.root_joint_index : UINT32_MAX;

		refresh_motion_joint();
		refresh_preview_mesh_reference();
		refresh_preview_animation_reference();
		update_preview_environment();
		create_display_entity();

		if (const mesh_internals_t* internals = resource_manager_t::get().find_internals<mesh_internals_t>(_preview_mesh))
			editor_world_controller_t::get().get_editor_world(_world)->fit_camera_to_bounds(internals->local_bounds);
		else if (!_skeleton.joints.empty())
			editor_world_controller_t::get().get_editor_world(_world)->fit_camera_to_bounds(_skeleton.local_bounds);

		refresh_info();
		refresh_joint_hierarchy();
		refresh_mask_items();
		refresh_title(_asset_name.c_str(), "S: ");
	}

	void editor_panel_skeleton_viewer_t::apply_edits(vector_t<skeleton_slot_def_t>&& slots, vector_t<skeleton_mask_def_t>&& masks, u32 selected_joint, u32 selected_slot, u32 motion_joint, resource_handle_t preview_mesh, resource_handle_t preview_animation)
	{
		if (_rename_slot_index != UINT32_MAX || _mask_name_edit_active)
		{
			editor_popup_controller_t::find(*_ui)->close_popup();
			_rename_slot_index	   = UINT32_MAX;
			_mask_name_edit_active = false;
		}

		if (_row_menu_open)
			editor_action_menu_controller_t::find(*_ui)->close_action_menu();

		editor_world_controller_t::get().get_editor_world(_world)->cancel_gizmo_action();
		_selected_joints.resize(0);
		_selected_joint_index = selected_joint;
		_selected_slot_index  = selected_slot;
		++_slot_generation;

		clear_mask_items();

		if (_skeleton.masks.size() != masks.size())
		{
			const auto restored_index = [&](u32 index) {
				if (index == UINT32_MAX)
					return UINT32_MAX;

				const char* name = _skeleton.masks[index].name;
				const auto	it	 = std::find_if(masks.begin(), masks.end(), [name](const skeleton_mask_def_t& mask) { return std::strcmp(mask.name, name) == 0; });

				return it == masks.end() ? UINT32_MAX : static_cast<u32>(it - masks.begin());
			};

			_selected_mask = restored_index(_selected_mask);
			_preview_mask  = restored_index(_preview_mask);
		}

		const bool preview_mesh_changed		 = _skeleton.preview_mesh != preview_mesh;
		const bool preview_animation_changed = _skeleton.preview_animation != preview_animation;

		_skeleton.slots				 = std::move(slots);
		_skeleton.masks				 = std::move(masks);
		_skeleton.motion_joint_index = motion_joint;
		_skeleton.preview_mesh		 = preview_mesh;
		_skeleton.preview_animation	 = preview_animation;

		if (preview_mesh_changed)
		{
			_preview_mesh = preview_mesh;
			refresh_preview_mesh_reference();
		}

		if (preview_animation_changed)
		{
			_preview_animation	  = preview_animation;
			_is_animation_playing = false;
			refresh_preview_animation_reference();
		}

		if (preview_mesh_changed)
			create_display_entity();
		else if (preview_animation_changed)
		{
			update_animation_player(true);

			if (_display_entity != NULL_ENTITY_ID)
				world_util_t::sync_resources(editor_world_controller_t::get().get_editor_world(_world)->get_world());
		}

		_motion_joint.refresh_title();
		refresh_info();
		refresh_joint_hierarchy();
		refresh_mask_items();
	}

	void editor_panel_skeleton_viewer_t::create_preview_world()
	{
		const vec2u16_t		 render_resolution = editor_surface_controller_t::get().get_main_surface().swapchain_size;
		const world_config_t init_config{
			.world			= world_init_config_t::make_preview(render_resolution),
			.render_context = world_render_context_config_t::make_preview(render_resolution),
		};

		editor_world_controller_t& controller = editor_world_controller_t::get();

		_world = controller.create_world(init_config, editor_world_camera_type_e::orbit, editor_world_edit_type_e::view_with_debug, on_world_tick, this);

		editor_world_t* const editor_world = controller.get_editor_world(_world);

		editor_world->set_gizmo_callbacks({
			.get_target	 = [](void* user_data, editor_gizmo_target_t& target) { return static_cast<editor_panel_skeleton_viewer_t*>(user_data)->get_slot_gizmo_target(target); },
			.begin		 = [](void* user_data) { return static_cast<editor_panel_skeleton_viewer_t*>(user_data)->begin_slot_gizmo(); },
			.update		 = [](void* user_data, const mat4x3_t& delta) { static_cast<editor_panel_skeleton_viewer_t*>(user_data)->update_slot_gizmo(delta); },
			.commit		 = [](void* user_data) { static_cast<editor_panel_skeleton_viewer_t*>(user_data)->commit_slot_gizmo(); },
			.cancel		 = [](void* user_data) { static_cast<editor_panel_skeleton_viewer_t*>(user_data)->cancel_slot_gizmo(); },
			.user_data	 = this,
			.allow_scale = true,
		});
		editor_world->set_preview_environment(editor_world_preview_environment_e::dark);
		_world_view.set_edit_world(_world);
	}
	void editor_panel_skeleton_viewer_t::update_preview_environment()
	{
		if (_world.is_null())
			return;

		const f32 spotlight_y = _skeleton.joints.empty() ? 5.0f : _skeleton.local_bounds.bounds_max.y * 2.0f;

		editor_world_controller_t::get().get_editor_world(_world)->set_preview_spotlight_height(spotlight_y);
	}

	void editor_panel_skeleton_viewer_t::destroy_preview_world()
	{
		if (_world.is_null())
			return;

		editor_world_controller_t::get().destroy_world(_world);

		_world			= {};
		_display_entity = NULL_ENTITY_ID;
		_slot_previews.resize(0);
	}

	void editor_panel_skeleton_viewer_t::create_display_entity()
	{
		if (_world.is_null())
			return;

		editor_world_controller_t::get().get_editor_world(_world)->cancel_gizmo_action();
		++_slot_generation;
		clear_display_entity();

		world_t& world = editor_world_controller_t::get().get_editor_world(_world)->get_world();

		_display_entity = world.create_entity("skeleton_viewer_mesh");

		editor_world_util_t::set_skeleton_preview(world, _display_entity, _skeleton_guid, _preview_mesh);
		update_animation_player(true);
		world_util_t::sync_resources(world);
	}

	void editor_panel_skeleton_viewer_t::clear_display_entity()
	{
		if (_display_entity == NULL_ENTITY_ID)
			return;

		world_t& world = editor_world_controller_t::get().get_editor_world(_world)->get_world();

		world.destroy_entity(_display_entity);
		_display_entity = NULL_ENTITY_ID;
	}

	void editor_panel_skeleton_viewer_t::draw_skeleton(world_t& world) const
	{
		const ecs_component_table_t&	   pose_table = world.get_component_table(type_id_t<component_system_skeleton_t>::value);
		const component_system_skeleton_t* pose		  = pose_table.find_as_const<component_system_skeleton_t>(_display_entity);

		if (pose == nullptr)
			return;

		resource_manager_t&		  resource_manager = resource_manager_t::get();
		const skeleton_runtime_t* skeleton		   = resource_manager.find_runtime<skeleton_runtime_t>(pose->skeleton);

		if (skeleton == nullptr)
			return;

		const auto*					 parents		= resource_manager.get_memory().get<u32>(skeleton->parent_indices);
		const auto*					 bind			= resource_manager.get_memory().get<mat4x3_t>(skeleton->bind_global_pose);
		const span_t<const mat4x3_t> bones			= world.get_animation_processor().get_skinning_matrices(pose->skinning_matrices);
		const mat4x3_t				 mesh_transform = world.calculate_entity_abs_matrix(_display_entity);
		world_debug_draw_t&			 debug_draw		= world.get_debug_draw();

		frame_vector_t<u8> selected = {};

		selected.resize(skeleton->joint_count, 0);

		const bool	   editing = _selected_mask != UINT32_MAX;
		const vec4f_t& accent  = editor_theme_t::get().color_accent1;
		const color_t  selected_color{accent.x, accent.y, accent.z, accent.w};

		for (const u32 joint_index : _selected_joints)
			selected[joint_index] = 1;

		for (u32 joint_index = 0; joint_index < skeleton->joint_count; ++joint_index)
		{
			const u32 parent = parents[joint_index];

			if (parent == SKELETON_JOINT_NO_PARENT)
				continue;

			const vec3f_t position		  = mesh_transform * (bones.data[joint_index] * bind[joint_index].get_translation());
			const vec3f_t parent_position = mesh_transform * (bones.data[parent] * bind[parent].get_translation());

			color_t color = selected[joint_index] != 0 ? selected_color : color_t::white;

			if (editing)
			{
				color = _joint_rows[joint_index].included ? selected_color : color_t::gray;

				if (selected[joint_index] != 0)
					color = color_t::yellow;
			}

			debug_draw.draw_line(parent_position, position, color, 2.0f, debug_draw_depth_e::always_visible);
		}

		if (_selected_joint_index != SKELETON_JOINT_NO_PARENT)
		{
			const mat4x3_t transform = mesh_transform * bones.data[_selected_joint_index] * bind[_selected_joint_index];
			const f32	   length	 = math::max(0.05f, (_skeleton.local_bounds.bounds_max - _skeleton.local_bounds.bounds_min).magnitude() * 0.08f) * 0.2f;

			editor_world_util_t::draw_transform_axes(debug_draw, transform, length, 2.0f, debug_draw_depth_e::always_visible);
		}
	}

	void editor_panel_skeleton_viewer_t::pick_mask_joint(const vec2f_t& pos)
	{
		if (_selected_mask == UINT32_MAX)
			return;

		world_t&	world = editor_world_controller_t::get().get_editor_world(_world)->get_world();
		const auto* pose  = world.get_component_table<component_system_skeleton_t>().find_as_const<component_system_skeleton_t>(_display_entity);

		if (pose == nullptr)
			return;

		resource_manager_t& resources = resource_manager_t::get();
		const auto*			skeleton  = resources.find_runtime<skeleton_runtime_t>(pose->skeleton);

		if (skeleton == nullptr)
			return;

		const auto*	   bind						   = resources.get_memory().get<mat4x3_t>(skeleton->bind_global_pose);
		const auto	   bones					   = world.get_animation_processor().get_skinning_matrices(pose->skinning_matrices);
		const mat4x3_t mesh						   = world.calculate_entity_abs_matrix(_display_entity);
		const f32	   radius					   = 7.0f * ui::get_valid_scale(_ui->get_ui_scale());
		f32			   best						   = radius * radius;
		u32			   picked					   = SKELETON_JOINT_NO_PARENT;
		vec2f_t		   points[MAX_SKELETON_BONES]  = {};
		bool		   visible[MAX_SKELETON_BONES] = {};

		for (u32 joint : _skeleton.evaluation_order)
		{
			const vec3f_t position = mesh * (bones.data[joint] * bind[joint].get_translation());
			visible[joint]		   = world.get_screen().world_to_screen(position, points[joint]);
			const u32 parent	   = _skeleton.joints[joint].parent_index;

			if (!visible[joint] || parent == SKELETON_JOINT_NO_PARENT || !visible[parent])
				continue;

			const vec2f_t segment  = points[parent] - points[joint];
			const vec2f_t offset   = pos - points[joint];
			const f32	  t		   = math::clamp(vec2f_t::dot(offset, segment) / math::max(segment.magnitude_sqr(), MATH_EPS), 0.0f, 1.0f);
			const f32	  distance = (offset - segment * t).magnitude_sqr();

			if (distance < best)
			{
				best   = distance;
				picked = joint;
			}
		}

		if (picked != SKELETON_JOINT_NO_PARENT)
			change_mask(mask_action_e::toggle, picked);
	}

	void editor_panel_skeleton_viewer_t::init_animation_controls()
	{
		ui::layout_tree_t&	  tree		   = _ui->get_tree();
		const editor_theme_t& theme		   = editor_theme_t::get();
		const ui::widget_id_t controls_row = _ui->allocate_widget();

		_ui->set_widget_debug_name(controls_row, "skeleton_animation_controls_row");
		tree.attach(_skeleton_fold.get_body(), controls_row);

		ui::layout_in_t& row_in = tree.in(controls_row);
		row_in.flow				= ui::flow_e::row;
		row_in.size_mode_x		= ui::axis_mode_e::parent_relative;
		row_in.size_mode_y		= ui::axis_mode_e::fixed;
		row_in.size_value		= {1.0f, theme.item_area_height};

		const ui::widget_id_t controls = _ui->allocate_widget();
		_ui->set_widget_debug_name(controls, "skeleton_animation_controls");
		tree.attach(controls_row, controls);
		tree.draw_order(controls) = tree.draw_order(controls_row) + 1;

		ui::layout_in_t& in = tree.in(controls);
		in.flow				= ui::flow_e::row;
		in.child_spacing	= theme.item_spacing;
		in.size_mode_x		= ui::axis_mode_e::parent_relative;
		in.size_value.x		= 1.0f;
		in.child_margins	= {0.0f, theme.margin_horizontal, 0.0f, theme.margin_horizontal};
		in.size_mode_y		= ui::axis_mode_e::fixed;
		in.size_value.y		= theme.item_area_height;
		in.pos_mode_x		= ui::pos_mode_e::relative_in_parent;
		in.pos_value.x		= 0.5f;
		in.anchor_x			= ui::anchor_e::center;

		_animation_play_button.init(*_ui,
									controls,
									{
										.icon			= ICON_PLAY,
										.toggled_icon	= ICON_PAUSE,
										.tooltip		= "Play",
										.on_clicked		= on_animation_play_pressed,
										.user_data		= this,
										.size			= theme.action_button_height,
										.icon_size		= theme.icon_default_px_size,
										.style			= editor_icon_button_style_e::toolbar_accent,
										.toggle_enabled = true,
									});

		_animation_reset_button.init(*_ui,
									 controls,
									 {
										 .icon		 = ICON_RESET,
										 .tooltip	 = "Reset",
										 .on_clicked = on_animation_reset_pressed,
										 .user_data	 = this,
										 .size		 = theme.action_button_height,
										 .icon_size	 = theme.icon_default_px_size,
										 .style		 = editor_icon_button_style_e::toolbar,
									 });

		_preview_slider.init(*_ui, controls, {.field = {.fields = {.data = &_preview_ratio_field, .size = 1}}, .display_label = false});
		_preview_time						= editor_misc_widgets_t::make_property_value_label(*_ui, controls);
		tree.in(_preview_time).size_mode_x	= ui::axis_mode_e::fixed;
		tree.in(_preview_time).size_value.x = theme.text_default_px_size * 4.5f;
		_ui->set_widget_text(_preview_time, "0.00 s");
		refresh_animation_controls();
	}

	void editor_panel_skeleton_viewer_t::refresh_motion_joint()
	{
		_motion_joint.close();

		frame_vector_t<editor_dropdown_item_t> items = {};

		items.reserve(_skeleton.joints.size() + 1);
		items.push_back({.text = "Automatic (Root Joint)", .value = UINT16_MAX});

		for (u32 i = 0; i < _skeleton.joints.size(); ++i)
			items.push_back({.text = _skeleton.joints[i].name.c_str(), .value = i});

		_motion_joint.set_items(items.data(), static_cast<u16>(items.size()));

		if (_skeleton.joints.empty())
			_ui->get_tree().in(_motion_joint.get_root()).flags |= ui::wf_disabled;
		else
			_ui->get_tree().in(_motion_joint.get_root()).flags &= ~ui::wf_disabled;
	}

	void editor_panel_skeleton_viewer_t::on_motion_joint_pressed(u16 value, void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		editor_world_controller_t::get().get_editor_world(viewer._world)->cancel_gizmo_action();
		on_slot_fields_edit_submitted(&viewer);

		if (!editor_command_skeleton_edit_t::begin(viewer))
			return;

		viewer._skeleton.motion_joint_index = value == UINT16_MAX ? SKELETON_JOINT_NO_PARENT : value;
		++viewer._slot_generation;
		editor_command_skeleton_edit_t::submit(viewer, "Skeleton Motion Joint", false);
	}

	void editor_panel_skeleton_viewer_t::on_in_place_edited(void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		editor_world_controller_t::get().get_editor_world(viewer._world)->cancel_gizmo_action();
		++viewer._slot_generation;
		viewer.update_animation_player(false);
	}

	void editor_panel_skeleton_viewer_t::refresh_animation_controls()
	{
		const bool disabled = _preview_animation == NULL_RESOURCE_HANDLE || _display_entity == NULL_ENTITY_ID;

		_animation_play_button.set_toggled(_is_animation_playing);
		_animation_play_button.set_disabled(disabled);
		_animation_reset_button.set_disabled(disabled);
		_ui->get_tree().set_visible(_preview_slider.get_root(), !disabled);
		_ui->get_tree().set_visible(_preview_time, !disabled);
	}

	void editor_panel_skeleton_viewer_t::update_animation_player(bool reset)
	{
		if (_display_entity == NULL_ENTITY_ID)
		{
			refresh_animation_controls();
			return;
		}

		world_t&			   world   = editor_world_controller_t::get().get_editor_world(_world)->get_world();
		ecs_component_table_t& players = world.get_component_table(type_id_t<component_animation_player_t>::value);

		if (_preview_animation == NULL_RESOURCE_HANDLE)
		{
			if (players.has(_display_entity))
				players.remove(_display_entity);
		}
		else
		{
			component_animation_player_t& player = players.add_or_get_as<component_animation_player_t>(_display_entity);

			player.animation  = _preview_animation;
			player.mask		  = _preview_mask == UINT32_MAX ? NULL_SID : TO_SID(static_cast<const char*>(_skeleton.masks[_preview_mask].name));
			player.is_looping = true;
			player.is_scrub	  = true;
			player.in_place	  = _in_place;

			if (reset)
			{
				_preview_slider.set_value(0.0f);
				_ui->set_widget_text(_preview_time, "0.00 s");
			}

			player.scrub_ratio = _preview_ratio;
		}

		refresh_animation_controls();
	}

	void editor_panel_skeleton_viewer_t::refresh_preview_animation_reference()
	{
		u64* field = &_preview_animation;

		_preview_animation_reference.set_reference({
			.callbacks	= {.edited = on_preview_animation_edited, .user_data = this},
			.fields		= {.data = &field, .size = 1},
			.asset_type = "animation"_hs,
			.filter_id	= _skeleton_guid,
		});
	}

	void editor_panel_skeleton_viewer_t::on_preview_animation_edited(void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		editor_world_t&					world  = *editor_world_controller_t::get().get_editor_world(viewer._world);

		world.cancel_gizmo_action();
		on_slot_fields_edit_submitted(&viewer);

		if (!editor_command_skeleton_edit_t::begin(viewer))
		{
			viewer._preview_animation = viewer._skeleton.preview_animation;
			viewer.refresh_preview_animation_reference();
			return;
		}

		++viewer._slot_generation;
		viewer._skeleton.preview_animation = viewer._preview_animation;
		viewer._is_animation_playing	   = false;
		editor_command_skeleton_edit_t::submit(viewer, "Skeleton Preview Animation", false);
		viewer.update_animation_player(true);

		if (viewer._display_entity != NULL_ENTITY_ID)
			world_util_t::sync_resources(world.get_world());
	}

	void editor_panel_skeleton_viewer_t::on_animation_play_pressed(bool toggled, void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		editor_world_controller_t::get().get_editor_world(viewer._world)->cancel_gizmo_action();
		++viewer._slot_generation;
		viewer._is_animation_playing = toggled;
		viewer.update_animation_player(false);
	}

	void editor_panel_skeleton_viewer_t::on_animation_reset_pressed(bool toggled, void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		editor_world_controller_t::get().get_editor_world(viewer._world)->cancel_gizmo_action();
		++viewer._slot_generation;
		viewer._is_animation_playing = false;
		viewer.update_animation_player(true);
	}

	void editor_panel_skeleton_viewer_t::refresh_preview_mesh_reference()
	{
		if (_ui == nullptr)
			return;

		u64* preview_mesh_field = &_preview_mesh;

		_preview_mesh_reference.set_reference({
			.callbacks =
				{
					.edited	   = on_preview_mesh_edited,
					.user_data = this,
				},
			.fields		= {.data = &preview_mesh_field, .size = 1},
			.asset_type = "mesh"_hs,
		});
	}

	void editor_panel_skeleton_viewer_t::refresh_info()
	{
		if (_ui == nullptr)
			return;

		_joint_count_text = "-";
		_root_joint_text  = "-";

		if (_skeleton_guid != 0)
		{
			if (_root_joint_index == UINT32_MAX)
			{
				_joint_count_text = "Failed";
			}
			else
			{
				_joint_count_text = std::to_string(_skeleton.joints.size());
				_root_joint_text  = std::to_string(_root_joint_index);
			}
		}

		_ui->set_widget_text(_joint_count_value, _joint_count_text.c_str());
		_ui->set_widget_text(_root_joint_value, _root_joint_text.c_str());

		ui::paint_layer_t&		  paint		  = _ui->get_paint();
		const editor_theme_t&	  theme		  = editor_theme_t::get();
		const ui::vg_text_style_t value_paint = {
			.font		 = theme.font_default,
			.color		 = _joint_count_text == "Failed" ? theme.color_accent_warn : theme.color_text0,
			.point_size	 = theme.text_default_px_size,
			.spacing	 = 0,
			.raster_mode = editor_text_rasterization_t::get_rasterization_type(),
		};
		paint.set_text(_joint_count_value, _ui->widget_text(_joint_count_value), _ui->widget_text_len(_joint_count_value), value_paint);
		paint.set_text(_root_joint_value, _ui->widget_text(_root_joint_value), _ui->widget_text_len(_root_joint_value), value_paint);
	}

	void editor_panel_skeleton_viewer_t::refresh_slot_entities()
	{
		world_t&	 world			   = editor_world_controller_t::get().get_editor_world(_world)->get_world();
		const size_t slot_count		   = _skeleton.slots.size();
		bool		 resources_changed = false;

		for (size_t i = slot_count; i < _slot_previews.size(); ++i)
		{
			if (_slot_previews[i].entity != NULL_ENTITY_ID)
			{
				world.destroy_entity(_slot_previews[i].entity);
				resources_changed = true;
			}
		}

		_slot_previews.resize(slot_count);

		for (size_t i = 0; i < slot_count; ++i)
		{
			const skeleton_slot_def_t& slot	   = _skeleton.slots[i];
			slot_preview_t&			   preview = _slot_previews[i];

			if (preview.mesh == slot.preview_mesh)
				continue;

			if (preview.entity != NULL_ENTITY_ID)
				world.destroy_entity(preview.entity);

			resources_changed = true;
			preview			  = {.mesh = slot.preview_mesh};

			if (slot.preview_mesh == NULL_RESOURCE_HANDLE)
				continue;

			preview.entity = world.create_entity("skeleton_viewer_slot");

			component_mesh_renderer_t& renderer = world.get_component_table(type_id_t<component_mesh_renderer_t>::value).add_or_get_as<component_mesh_renderer_t>(preview.entity);
			mesh_def_t				   mesh_def = {};

			renderer.mesh = slot.preview_mesh;

			if (editor_asset_io_t::load_mesh_def(slot.preview_mesh, mesh_def) && !mesh_def.preview_materials.empty())
			{
				for (const resource_handle_t material : mesh_def.preview_materials)
					renderer.materials.push_back(material);
			}
			else
			{
				for (size_t material_index = 0; material_index < decltype(renderer.materials)::capacity; ++material_index)
					renderer.materials.push_back(DEFAULT_OPAQUE_MATERIAL_ASSET_GUID);
			}
		}

		if (resources_changed)
			world_util_t::sync_resources(world);

		update_slot_entity_transforms(world);
	}

	void editor_panel_skeleton_viewer_t::update_slot_entity_transforms(world_t& world)
	{
		if (_slot_previews.empty())
			return;

		const component_system_skeleton_t* pose = world.get_component_table(type_id_t<component_system_skeleton_t>::value).find_as_const<component_system_skeleton_t>(_display_entity);

		if (pose == nullptr)
			return;

		resource_manager_t&		  resources = resource_manager_t::get();
		const skeleton_runtime_t* skeleton	= resources.find_runtime<skeleton_runtime_t>(pose->skeleton);

		if (skeleton == nullptr)
			return;

		const auto*					 bind			= resources.get_memory().get<mat4x3_t>(skeleton->bind_global_pose);
		const span_t<const mat4x3_t> bones			= world.get_animation_processor().get_skinning_matrices(pose->skinning_matrices);
		const mat4x3_t				 mesh_transform = world.calculate_entity_abs_matrix(_display_entity);
		bool						 updated		= false;

		for (size_t i = 0; i < _slot_previews.size(); ++i)
		{
			const skeleton_slot_def_t& slot	   = _skeleton.slots[i];
			const slot_preview_t&	   preview = _slot_previews[i];

			if (preview.entity == NULL_ENTITY_ID || slot.slot_joint_index == SKELETON_JOINT_NO_PARENT)
				continue;

			const mat4x3_t parent	= mesh_transform * bones.data[slot.slot_joint_index] * bind[slot.slot_joint_index];
			vec3f_t		   position = vec3f_t::zero;
			quat_t		   rotation = quat_t::identity;
			vec3f_t		   scale	= vec3f_t::one;

			parent.decompose(position, rotation, scale);
			world.set_entity_pos_local(preview.entity, parent * slot.local_position);
			world.set_entity_rot_local(preview.entity, (rotation * slot.local_rotation).normalized());
			world.set_entity_scale_local(preview.entity, slot.preview_scale);
			world.mark_entity_teleported(preview.entity);

			updated = true;
		}

		if (updated)
			world.update_world_transforms();
	}

	void editor_panel_skeleton_viewer_t::on_slot_preview_mesh_edited(void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		if (viewer._selected_slot_index == UINT32_MAX)
		{
			viewer.refresh_slot_fields();

			return;
		}

		viewer._skeleton.slots[viewer._selected_slot_index].preview_mesh = viewer._slot_preview_mesh;
		viewer.refresh_slot_entities();
	}

	void editor_panel_skeleton_viewer_t::init_slot_fields()
	{
		const ui::widget_id_t		slot_body		 = _slot_fold.get_body();
		const editor_property_row_t preview_mesh_row = editor_misc_widgets_t::make_property_row_with_label(*_ui, slot_body, "Preview Mesh");
		u64*						mesh_field		 = &_slot_preview_mesh;

		_slot_preview_mesh_reference.init(*_ui,
										  preview_mesh_row.right,
										  {
											  .callbacks  = {.edit_begin = on_slot_fields_edit_begin, .edited = on_slot_preview_mesh_edited, .edit_submitted = on_slot_fields_edit_submitted, .user_data = this},
											  .fields	  = {.data = &mesh_field, .size = 1},
											  .asset_type = "mesh"_hs,
										  });

		const editor_widget_callbacks_t callbacks{
			.edit_begin		= on_slot_fields_edit_begin,
			.edited			= on_slot_fields_edited,
			.edit_submitted = on_slot_fields_edit_submitted,
			.user_data		= this,
		};

		const editor_property_row_t preview_scale_row = editor_misc_widgets_t::make_property_row_with_label(*_ui, slot_body, "Preview Scale");
		_slot_preview_scale_field.init(*_ui, preview_scale_row.right, {.callbacks = callbacks});

		const editor_property_row_t position_row = editor_misc_widgets_t::make_property_row_with_label(*_ui, slot_body, "Local Position");
		_slot_position_field.init(*_ui, position_row.right, {.callbacks = callbacks});

		const editor_property_row_t rotation_row = editor_misc_widgets_t::make_property_row_with_label(*_ui, slot_body, "Local Rotation");
		_slot_rotation_field.init(*_ui, rotation_row.right, {.callbacks = callbacks});

		const ui::widget_id_t fields[] = {_slot_preview_mesh_reference.get_root(), _slot_preview_scale_field.get_root(), _slot_position_field.get_root(), _slot_rotation_field.get_root()};

		for (const ui::widget_id_t field : fields)
		{
			ui::layout_in_t& in = _ui->get_tree().in(field);

			in.size_mode_x = ui::axis_mode_e::fill;
			in.pos_mode_y  = ui::pos_mode_e::relative_in_parent;
			in.pos_value.y = 0.5f;
			in.anchor_y	   = ui::anchor_e::center;
		}

		editor_misc_widgets_t::apply_alternating_row_backgrounds(*_ui, slot_body);
		refresh_slot_fields();
	}

	void editor_panel_skeleton_viewer_t::refresh_slot_fields()
	{
		const bool				enabled = _selected_slot_index != UINT32_MAX;
		const resource_handle_t mesh	= enabled ? _skeleton.slots[_selected_slot_index].preview_mesh : NULL_RESOURCE_HANDLE;

		if (_slot_preview_mesh != mesh)
		{
			_slot_preview_mesh = mesh;

			u64* mesh_field = &_slot_preview_mesh;

			_slot_preview_mesh_reference.set_reference({
				.callbacks	= {.edit_begin = on_slot_fields_edit_begin, .edited = on_slot_preview_mesh_edited, .edit_submitted = on_slot_fields_edit_submitted, .user_data = this},
				.fields		= {.data = &mesh_field, .size = 1},
				.asset_type = "mesh"_hs,
			});
		}

		ui::layout_tree_t&	  tree	   = _ui->get_tree();
		const ui::widget_id_t fields[] = {_slot_preview_mesh_reference.get_root(), _slot_preview_scale_field.get_root(), _slot_position_field.get_root(), _slot_rotation_field.get_root()};

		for (const ui::widget_id_t field : fields)
		{
			if (enabled)
				tree.in(field).flags &= ~ui::wf_disabled;
			else
				tree.in(field).flags |= ui::wf_disabled;
		}

		_slot_position_field.set_value(enabled ? _skeleton.slots[_selected_slot_index].local_position : vec3f_t::zero);
		_slot_preview_scale_field.set_value(enabled ? _skeleton.slots[_selected_slot_index].preview_scale : vec3f_t::one);
		_slot_rotation_field.set_value(enabled ? _skeleton.slots[_selected_slot_index].local_rotation : quat_t::identity);
	}

	void editor_panel_skeleton_viewer_t::refresh_mask_button()
	{
		ui::layout_in_t& in = _ui->get_tree().in(_make_mask_button.get_root());

		if (_skeleton_guid == NULL_SID)
			in.flags |= ui::wf_disabled;
		else
			in.flags &= ~ui::wf_disabled;
	}

	void editor_panel_skeleton_viewer_t::refresh_joint_selection()
	{
		refresh_joint_backgrounds();
		refresh_slot_fields();
		refresh_mask_button();
	}

	void editor_panel_skeleton_viewer_t::clear_mask_items()
	{
		for (const mask_item_t& item : _mask_items)
			_ui->deallocate_widget(item.root);

		_mask_items.resize(0);
	}

	void editor_panel_skeleton_viewer_t::refresh_mask_items()
	{
		clear_mask_items();

		ui::layout_tree_t&					   tree	   = _ui->get_tree();
		const editor_theme_t&				   theme   = editor_theme_t::get();
		frame_vector_t<editor_dropdown_item_t> choices = {};
		choices.reserve(_skeleton.masks.size() + 1);
		choices.push_back({.text = "None (all joints)", .value = UINT16_MAX});
		_mask_items.resize(_skeleton.masks.size());

		for (u32 i = 0; i < _mask_items.size(); ++i)
		{
			const skeleton_mask_def_t& mask		 = _skeleton.masks[i];
			mask_item_t&			   item		 = _mask_items[i];
			const auto				   same_name = [&mask](const skeleton_mask_def_t& other) { return &mask != &other && std::strcmp(other.name, mask.name) == 0; };
			item.duplicate_name					 = std::any_of(_skeleton.masks.begin(), _skeleton.masks.end(), same_name);
			choices.push_back({.text = mask.name, .value = i});
			item.root = _ui->allocate_widget();
			tree.attach(_mask_list, item.root);
			_ui->set_widget_debug_name(item.root, "skeleton_mask");

			ui::layout_in_t& row = tree.in(item.root);
			row.flags |= ui::wf_input | ui::wf_focusable | ui::wf_key_click;
			row.size_mode_x	  = ui::axis_mode_e::parent_relative;
			row.size_mode_y	  = ui::axis_mode_e::fixed;
			row.size_value	  = {1.0f, theme.item_height};
			row.flow		  = ui::flow_e::row;
			row.child_spacing = theme.item_spacing;
			row.child_margins = {0.0f, 0.0f, 0.0f, theme.margin_horizontal};
			_ui->get_input().set_listener(item.root, {.on_click = on_mask_row, .user_data = this});

			const ui::widget_id_t name_frame = _ui->allocate_widget();
			tree.attach(item.root, name_frame);
			tree.in(name_frame).size_mode_x		= ui::axis_mode_e::fill;
			tree.in(name_frame).size_mode_y		= ui::axis_mode_e::parent_relative;
			tree.in(name_frame).size_value.y	= 1.0f;
			tree.in(name_frame).child_clip_mode = ui::clip_mode_e::scissor_rect;

			const ui::widget_id_t label = editor_misc_widgets_t::make_property_value_label(*_ui, name_frame);
			_ui->set_widget_text(label, mask.name);

			if (item.duplicate_name)
				_ui->get_paint().def(label).text.color = theme.color_accent_warn;

			item.count									= editor_misc_widgets_t::make_property_value_label(*_ui, item.root);
			tree.in(item.count).size_mode_x				= ui::axis_mode_e::fixed;
			tree.in(item.count).size_value.x			= theme.text_default_px_size * 5.0f;
			_ui->get_paint().def(item.count).text.color = theme.color_text_label;

			item.menu = editor_misc_widgets_t::make_property_value_label(*_ui, item.root);
			_ui->set_widget_text(item.menu, "...");
			ui::layout_in_t& menu = tree.in(item.menu);
			menu.flags |= ui::wf_input | ui::wf_focusable | ui::wf_key_click;
			menu.size_mode_x = ui::axis_mode_e::fixed;
			menu.size_value	 = {theme.item_height, theme.item_height};
			_ui->get_paint().set_hover_color(item.menu, theme.color_accent1);
			_ui->get_input().set_listener(item.menu, {.on_click = on_mask_row, .user_data = this});

			item.remove = editor_icon_widgets_t::add_toolbar_icon_button(*_ui, item.root, ICON_TRASH, theme.item_height - 2.0f, theme.text_small_px_size);
			_ui->get_input().set_listener(item.remove, {.on_click = on_mask_row, .user_data = this});
		}

		char count[16] = {};
		std::snprintf(count, sizeof(count), "%zu", _mask_items.size());
		_masks_fold.set_badge_text(count);
		tree.set_visible(_mask_list, !_mask_items.empty());
		_preview_mask_dropdown.set_items(choices.data(), static_cast<u16>(choices.size()));
		refresh_mask_state();
		update_animation_player(false);
	}

	void editor_panel_skeleton_viewer_t::edit_mask(u32 index)
	{
		editor_world_controller_t::get().get_editor_world(_world)->cancel_gizmo_action();
		on_slot_fields_edit_submitted(this);
		_selected_mask = index;
		_preview_mask  = index;

		if (index != UINT32_MAX)
		{
			_hierarchy_fold.set_fold(false);

			if (_mask_items[index].duplicate_name)
				_world_view.show_toast("Duplicate mask name. Rename it before previewing or assigning it.", 4.0f);
		}

		_preview_mask_dropdown.refresh_title();
		refresh_mask_state();
		update_animation_player(false);
	}

	void editor_panel_skeleton_viewer_t::refresh_mask_state()
	{
		const bool			  editing = _selected_mask != UINT32_MAX;
		ui::layout_tree_t&	  tree	  = _ui->get_tree();
		const editor_theme_t& theme	  = editor_theme_t::get();
		tree.set_visible(_slot_fold.get_root(), !editing);
		tree.set_visible(_mask_toolbar, editing);
		tree.set_visible(_mask_hint, editing);

		char title[288] = {};

		if (editing)
			std::snprintf(title, sizeof(title), "Editing %s", _skeleton.masks[_selected_mask].name);

		_hierarchy_fold.set_text(editing ? title : "Hierarchy");

		for (u32 i = 0; i < _mask_items.size(); ++i)
		{
			const size_t count	  = _skeleton.masks[i].joint_indices.size();
			char		 text[32] = {};
			std::snprintf(text, sizeof(text), "%zu %s", count, count == 1 ? "joint" : "joints");
			_ui->set_widget_text(_mask_items[i].count, text);
			const editor_tree_row_style_e style = i % 2 == 0 ? editor_tree_row_style_e::even : editor_tree_row_style_e::odd;
			editor_misc_widgets_t::set_tree_row_background(*_ui, _mask_items[i].root, i == _selected_mask ? editor_tree_row_style_e::selected_focused : style);
		}

		for (joint_row_t& row : _joint_rows)
		{
			if (row.slot_index != UINT32_MAX)
				continue;

			tree.set_visible(row.mask_box, editing);
			row.included							   = false;
			row.mixed								   = false;
			_ui->get_paint().def(row.label).text.color = theme.color_text0;
		}

		refresh_joint_visibility();

		if (!editing)
			return;

		for (u32 joint : _skeleton.masks[_selected_mask].joint_indices)
			_joint_rows[joint].included = true;

		for (size_t i = _skeleton.evaluation_order.size(); i != 0; --i)
		{
			const u32		   index  = _skeleton.evaluation_order[i - 1];
			const joint_row_t& row	  = _joint_rows[index];
			const u32		   parent = _skeleton.joints[index].parent_index;

			if (parent != SKELETON_JOINT_NO_PARENT)
				_joint_rows[parent].mixed |= row.mixed || row.included != _joint_rows[parent].included;

			ui::vg_rect_paint_t& box				   = _ui->get_paint().def(row.mask_box).rect;
			box.fill_color_a						   = row.included ? theme.color_accent1_dim : theme.color_frame;
			box.fill_color_b						   = box.fill_color_a;
			box.outline_color						   = row.included || row.mixed ? theme.color_accent1 : theme.color_panel_light2;
			_ui->get_paint().def(row.label).text.color = row.included ? theme.color_accent1_light : theme.color_text_label;
			tree.set_visible(row.mask_mark, row.included || row.mixed);
			_ui->set_widget_text(row.mask_mark, row.mixed ? ICON_MINUS : ICON_CHECK);
		}
	}

	void editor_panel_skeleton_viewer_t::change_mask(mask_action_e action, u32 joint)
	{
		frame_vector_t<u8> included = {};
		included.resize(_skeleton.joints.size());

		for (u32 i = 0; i < included.size(); ++i)
		{
			const bool current = _joint_rows[i].included;

			if (action == mask_action_e::toggle)
				included[i] = current;
			else if (action == mask_action_e::invert)
				included[i] = !current;
			else
				included[i] = false;
		}

		if (action == mask_action_e::toggle)
		{
			const bool		   single = process_t::is_key_down(input_code_e::key_lalt) || process_t::is_key_down(input_code_e::key_ralt);
			const joint_row_t& row	  = _joint_rows[joint];
			included[joint]			  = !row.included || (row.mixed && !single);

			if (!single)
			{
				auto it = std::find(_joint_visual_order.begin(), _joint_visual_order.end(), joint);

				for (++it; it != _joint_visual_order.end() && _joint_rows[*it].depth > row.depth; ++it)
				{
					if (_joint_rows[*it].slot_index == UINT32_MAX)
						included[*it] = included[joint];
				}
			}
		}

		if (!editor_command_skeleton_edit_t::begin(*this))
			return;

		vector_t<u32>& indices = _skeleton.masks[_selected_mask].joint_indices;
		indices.resize(0);
		indices.reserve(included.size());

		for (u32 i = 0; i < included.size(); ++i)
		{
			if (included[i] != 0)
				indices.push_back(i);
		}

		if (editor_command_skeleton_edit_t::submit(*this, "Edit Animation Mask", false))
			refresh_mask_state();
	}

	void editor_panel_skeleton_viewer_t::on_mask_control(ui::input_router_t& router, ui::widget_id_t id, const vec2f_t& pos, ui::mouse_button_e button, void* user_data)
	{
		if (button != ui::mouse_button_e::left)
			return;

		auto& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		if (id == viewer._make_mask_button.get_root())
			viewer.request_mask_name(mask_action_e::create);
		else if (id == viewer._mask_controls[0].get_root())
			viewer.change_mask(mask_action_e::none);
		else if (id == viewer._mask_controls[1].get_root())
			viewer.change_mask(mask_action_e::invert);
		else
			viewer.edit_mask(UINT32_MAX);
	}

	void editor_panel_skeleton_viewer_t::on_mask_row(ui::input_router_t& router, ui::widget_id_t id, const vec2f_t& pos, ui::mouse_button_e button, void* user_data)
	{
		if (button != ui::mouse_button_e::left && button != ui::mouse_button_e::right)
			return;

		auto&	   viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		const auto item	  = std::find_if(viewer._mask_items.begin(), viewer._mask_items.end(), [id](const mask_item_t& row) { return row.root == id || row.menu == id || row.remove == id; });
		const u32  index  = static_cast<u32>(item - viewer._mask_items.begin());
		viewer._menu_mask = index;

		if (button == ui::mouse_button_e::left && item->root == id)
		{
			viewer.edit_mask(viewer._selected_mask == index ? UINT32_MAX : index);
			return;
		}

		if (button == ui::mouse_button_e::left && item->remove == id)
		{
			on_mask_menu_action(static_cast<u16>(mask_action_e::remove), &viewer);
			return;
		}

		static const editor_action_menu_row_desc_t actions[] = {
			{.text = "Rename", .command = static_cast<u16>(mask_action_e::rename)},
			{.text = "Duplicate", .command = static_cast<u16>(mask_action_e::duplicate)},
			{.text = "Delete", .command = static_cast<u16>(mask_action_e::remove)},
		};

		editor_action_menu_controller_t::find(*viewer._ui)
			->request_action_menu({
				.style			   = make_default_action_menu_style(editor_theme_t::get()),
				.rows			   = actions,
				.command_fn		   = on_mask_menu_action,
				.command_user_data = &viewer,
				.closed_fn		   = [](void* data) { static_cast<editor_panel_skeleton_viewer_t*>(data)->_row_menu_open = false; },
				.closed_user_data  = &viewer,
				.pos			   = pos,
				.row_count		   = static_cast<u16>(std::size(actions)),
			});

		viewer._row_menu_open = true;
	}

	void editor_panel_skeleton_viewer_t::on_mask_menu_action(u16 action, void* user_data)
	{
		auto&	   viewer	 = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		const auto operation = static_cast<mask_action_e>(action);

		if (operation != mask_action_e::remove)
		{
			viewer.request_mask_name(operation);
			return;
		}

		editor_world_controller_t::get().get_editor_world(viewer._world)->cancel_gizmo_action();
		on_slot_fields_edit_submitted(&viewer);

		if (!editor_command_skeleton_edit_t::begin(viewer))
			return;

		const u32 index = viewer._menu_mask;
		viewer._skeleton.masks.erase(viewer._skeleton.masks.begin() + index);

		for (u32* current : {&viewer._selected_mask, &viewer._preview_mask})
		{
			if (*current == index)
				*current = UINT32_MAX;
			else if (*current != UINT32_MAX && *current > index)
				--*current;
		}

		if (editor_command_skeleton_edit_t::submit(viewer, "Delete Animation Mask", false))
			viewer.refresh_mask_items();
	}

	void editor_panel_skeleton_viewer_t::request_mask_name(mask_action_e action)
	{
		editor_world_controller_t::get().get_editor_world(_world)->cancel_gizmo_action();
		on_slot_fields_edit_submitted(this);
		const ui::widget_id_t	anchor	  = action == mask_action_e::create ? _make_mask_button.get_root() : _mask_items[_menu_mask].root;
		const ui::layout_out_t& out		  = _ui->get_tree().out(anchor);
		char					name[256] = {};

		if (action == mask_action_e::rename)
			std::snprintf(name, sizeof(name), "%s", _skeleton.masks[_menu_mask].name);
		else
		{
			const char* base   = action == mask_action_e::create ? "Mask" : _skeleton.masks[_menu_mask].name;
			u32			suffix = 1;

			do
			{
				std::snprintf(name, sizeof(name), "%.240s %u", base, suffix++);
			} while (std::any_of(_skeleton.masks.begin(), _skeleton.masks.end(), [&](const skeleton_mask_def_t& mask) { return std::strcmp(mask.name, name) == 0; }));
		}

		_mask_name_action	   = action;
		_mask_name_edit_active = true;

		editor_popup_controller_t::find(*_ui)->request_input_popup({
			.submitted	 = on_mask_name_submitted,
			.cancelled	 = [](void* data) { static_cast<editor_panel_skeleton_viewer_t*>(data)->_mask_name_edit_active = false; },
			.user_data	 = this,
			.text		 = name,
			.placeholder = "Mask name",
			.pos		 = out.pos,
			.width		 = out.size.x / ui::get_valid_scale(_ui->get_ui_scale()),
		});
	}

	void editor_panel_skeleton_viewer_t::on_mask_name_submitted(const char* value, void* user_data)
	{
		auto& viewer				  = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		viewer._mask_name_edit_active = false;
		const mask_action_e action	  = viewer._mask_name_action;
		const bool			rename	  = action == mask_action_e::rename;
		auto&				masks	  = viewer._skeleton.masks;

		if (std::strspn(value, " \t") == std::strlen(value) || std::strlen(value) >= sizeof(skeleton_mask_def_t::name))
		{
			viewer._world_view.show_toast("Enter a mask name of up to 255 bytes");
			return;
		}

		if (rename && std::strcmp(value, masks[viewer._menu_mask].name) == 0)
			return;

		const sid_t hash  = TO_SID(value);
		const auto	match = std::find_if(masks.begin(), masks.end(), [hash](const skeleton_mask_def_t& mask) { return TO_SID(static_cast<const char*>(mask.name)) == hash; });

		if (match != masks.end())
		{
			viewer._world_view.show_toast("That mask name is already in use");
			return;
		}

		if (!editor_command_skeleton_edit_t::begin(viewer))
			return;

		if (!rename)
		{
			skeleton_mask_def_t mask = {};

			if (action == mask_action_e::duplicate)
				mask.joint_indices = masks[viewer._menu_mask].joint_indices;

			masks.push_back(std::move(mask));
		}

		const u32 index = rename ? viewer._menu_mask : static_cast<u32>(masks.size() - 1);
		std::snprintf(masks[index].name, sizeof(masks[index].name), "%s", value);

		if (!editor_command_skeleton_edit_t::submit(viewer, rename ? "Rename Animation Mask" : "Create Animation Mask", false))
			return;

		if (!rename)
		{
			viewer._selected_mask = index;
			viewer._preview_mask  = index;
			viewer._hierarchy_fold.set_fold(false);
		}

		viewer.refresh_mask_items();
	}

	void editor_panel_skeleton_viewer_t::on_mask_joint_clicked(ui::input_router_t& router, ui::widget_id_t id, const vec2f_t& pos, ui::mouse_button_e button, void* user_data)
	{
		if (button != ui::mouse_button_e::left)
			return;

		auto&	   viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		const auto row	  = std::find_if(viewer._joint_rows.begin(), viewer._joint_rows.end(), [id](const joint_row_t& joint) { return joint.mask_box == id; });
		viewer.change_mask(mask_action_e::toggle, row->joint_index);
	}

	void editor_panel_skeleton_viewer_t::select_row(u32 row_index, bool extend_range, bool toggle)
	{
		editor_world_controller_t::get().get_editor_world(_world)->cancel_gizmo_action();

		on_slot_fields_edit_submitted(this);

		const joint_row_t& row = _joint_rows[row_index];

		_ui->get_input().set_focus(row.root, false);

		if (row.slot_index != UINT32_MAX)
		{
			_selected_joints.resize(0);
			_joint_selection_anchor = SKELETON_JOINT_NO_PARENT;
		}
		else if (extend_range && _joint_selection_anchor != SKELETON_JOINT_NO_PARENT && _joint_rows[_joint_selection_anchor].visible)
		{
			const auto anchor = std::find(_joint_visual_order.begin(), _joint_visual_order.end(), _joint_selection_anchor);
			const auto target = std::find(_joint_visual_order.begin(), _joint_visual_order.end(), row_index);
			const i32  step	  = anchor < target ? 1 : -1;
			_selected_joints.resize(0);

			for (auto it = anchor; it != target; it += step)
			{
				const joint_row_t& joint = _joint_rows[*it];

				if (joint.visible && joint.slot_index == UINT32_MAX)
					_selected_joints.push_back(joint.joint_index);
			}

			_selected_joints.push_back(row.joint_index);
		}
		else
		{
			if (!toggle || extend_range)
				_selected_joints.resize(0);

			const auto selected = std::find(_selected_joints.begin(), _selected_joints.end(), row.joint_index);

			if (selected == _selected_joints.end())
				_selected_joints.push_back(row.joint_index);
			else
				_selected_joints.erase(selected);

			_joint_selection_anchor = row.joint_index;
		}

		_selected_joint_index = _selected_joints.empty() ? SKELETON_JOINT_NO_PARENT : _selected_joints.back();
		_selected_slot_index  = row.slot_index;
		++_slot_generation;

		refresh_joint_selection();
	}

	void editor_panel_skeleton_viewer_t::assign_slot_name(skeleton_slot_def_t& slot, const char* base) const
	{
		u32 suffix = 2;
		std::snprintf(slot.slot_name, sizeof(slot.slot_name), "%s", base);

		while (std::any_of(_skeleton.slots.begin(), _skeleton.slots.end(), [&](const skeleton_slot_def_t& other) { return std::strcmp(other.slot_name, slot.slot_name) == 0; }))
			std::snprintf(slot.slot_name, sizeof(slot.slot_name), "%.116s %u", base, suffix++);
	}

	void editor_panel_skeleton_viewer_t::add_slot()
	{
		BRC_ASSERT(_selected_joint_index != SKELETON_JOINT_NO_PARENT);

		on_slot_fields_edit_submitted(this);

		if (!editor_command_skeleton_edit_t::begin(*this))
			return;

		skeleton_slot_def_t slot{.slot_joint_index = _selected_joint_index};
		assign_slot_name(slot, "Slot");

		_joint_rows[_selected_joint_index].expanded = true;
		_skeleton.slots.push_back(slot);
		_selected_slot_index  = static_cast<u32>(_skeleton.slots.size() - 1);
		_selected_joint_index = SKELETON_JOINT_NO_PARENT;
		++_slot_generation;

		refresh_joint_hierarchy();
		editor_command_skeleton_edit_t::submit(*this, "Skeleton Add Slot", false);
	}

	void editor_panel_skeleton_viewer_t::duplicate_slot()
	{
		BRC_ASSERT(_selected_slot_index != UINT32_MAX);

		editor_world_controller_t::get().get_editor_world(_world)->cancel_gizmo_action();
		on_slot_fields_edit_submitted(this);

		if (!editor_command_skeleton_edit_t::begin(*this))
			return;

		skeleton_slot_def_t slot						 = _skeleton.slots[_selected_slot_index];
		char				name[sizeof(slot.slot_name)] = {};
		std::snprintf(name, sizeof(name), "%.122s Copy", slot.slot_name);
		assign_slot_name(slot, name);
		_skeleton.slots.push_back(slot);
		_selected_slot_index = static_cast<u32>(_skeleton.slots.size() - 1);
		++_slot_generation;

		refresh_joint_hierarchy();
		editor_command_skeleton_edit_t::submit(*this, "Skeleton Duplicate Slot", false);
	}

	void editor_panel_skeleton_viewer_t::delete_slot()
	{
		BRC_ASSERT(_selected_slot_index != UINT32_MAX);

		editor_world_controller_t::get().get_editor_world(_world)->cancel_gizmo_action();
		on_slot_fields_edit_submitted(this);

		if (!editor_command_skeleton_edit_t::begin(*this))
			return;

		const slot_preview_t& preview = _slot_previews[_selected_slot_index];

		if (preview.entity != NULL_ENTITY_ID)
		{
			world_t& world = editor_world_controller_t::get().get_editor_world(_world)->get_world();
			world.destroy_entity(preview.entity);
			world_util_t::sync_resources(world);
		}

		_slot_previews.erase(_slot_previews.begin() + _selected_slot_index);
		_selected_joint_index = _skeleton.slots[_selected_slot_index].slot_joint_index;
		_skeleton.slots.erase(_skeleton.slots.begin() + _selected_slot_index);
		_selected_slot_index = UINT32_MAX;
		++_slot_generation;

		refresh_joint_hierarchy();
		editor_command_skeleton_edit_t::submit(*this, "Skeleton Delete Slot", false);
	}

	void editor_panel_skeleton_viewer_t::rename_slot()
	{
		BRC_ASSERT(_selected_slot_index != UINT32_MAX);

		editor_action_menu_controller_t::find(*_ui)->close_action_menu();

		const joint_row_t&		row		  = _joint_rows[_skeleton.joints.size() + _selected_slot_index];
		const ui::layout_out_t& row_out	  = _ui->get_tree().out(row.root);
		const ui::layout_out_t& label_out = _ui->get_tree().out(row.label);
		const f32				scale	  = ui::get_valid_scale(_ui->get_ui_scale());

		_rename_slot_index = _selected_slot_index;
		editor_popup_controller_t::find(*_ui)->request_input_popup({
			.submitted	 = on_slot_rename_submitted,
			.cancelled	 = [](void* user_data) { static_cast<editor_panel_skeleton_viewer_t*>(user_data)->_rename_slot_index = UINT32_MAX; },
			.user_data	 = this,
			.text		 = _skeleton.slots[_rename_slot_index].slot_name,
			.placeholder = "Slot Name",
			.pos		 = {label_out.pos.x, row_out.pos.y},
			.width		 = (row_out.pos.x + row_out.size.x - label_out.pos.x) / scale,
		});
	}

	void editor_panel_skeleton_viewer_t::on_slot_rename_submitted(const char* value, void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer	   = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		const u32						slot_index = viewer._rename_slot_index;

		viewer._rename_slot_index = UINT32_MAX;

		auto& slots = viewer._skeleton.slots;

		if (std::strspn(value, " \t") == std::strlen(value) || std::strlen(value) >= sizeof(skeleton_slot_def_t::slot_name))
		{
			viewer._world_view.show_toast("Enter a slot name of up to 127 bytes");
			return;
		}

		if (std::strcmp(value, slots[slot_index].slot_name) == 0)
			return;

		const sid_t hash = TO_SID(value);

		if (std::any_of(slots.begin(), slots.end(), [hash](const skeleton_slot_def_t& slot) { return TO_SID(slot.slot_name) == hash; }))
		{
			viewer._world_view.show_toast("That slot name is already in use");
			return;
		}

		on_slot_fields_edit_submitted(&viewer);

		if (!editor_command_skeleton_edit_t::begin(viewer))
			return;

		skeleton_slot_def_t& slot = slots[slot_index];
		std::snprintf(slot.slot_name, sizeof(slot.slot_name), "%s", value);
		viewer._ui->set_widget_text(viewer._joint_rows[viewer._skeleton.joints.size() + slot_index].label, slot.slot_name);
		editor_command_skeleton_edit_t::submit(viewer, "Skeleton Rename Slot", false);
	}

	void editor_panel_skeleton_viewer_t::open_row_menu(const vec2f_t& pos)
	{
		static const editor_action_menu_row_desc_t joint_actions[] = {
			{
				.text	 = "Add Slot",
				.command = SKELETON_VIEWER_ADD_SLOT,
			},
		};
		static const editor_action_menu_row_desc_t slot_actions[] = {
			{
				.text	 = "Rename",
				.command = SKELETON_VIEWER_RENAME_SLOT,
			},
			{
				.text	  = "Duplicate",
				.shortcut = "CTRL+D",
				.command  = SKELETON_VIEWER_DUPLICATE_SLOT,
			},
			{
				.text	  = "Delete",
				.shortcut = "X / DEL",
				.command  = SKELETON_VIEWER_DELETE_SLOT,
			},
		};
		const bool is_slot = _selected_slot_index != UINT32_MAX;

		editor_action_menu_controller_t::find(*_ui)->request_action_menu({
			.style			   = make_default_action_menu_style(editor_theme_t::get()),
			.rows			   = is_slot ? slot_actions : joint_actions,
			.command_fn		   = on_row_menu_action,
			.command_user_data = this,
			.closed_fn		   = [](void* user_data) { static_cast<editor_panel_skeleton_viewer_t*>(user_data)->_row_menu_open = false; },
			.closed_user_data  = this,
			.pos			   = pos,
			.row_count		   = static_cast<u16>(is_slot ? 3 : 1),
		});
		_row_menu_open = true;
	}

	void editor_panel_skeleton_viewer_t::on_row_menu_action(u16 action, void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		switch (action)
		{
		case SKELETON_VIEWER_ADD_SLOT:
			viewer.add_slot();
			break;
		case SKELETON_VIEWER_RENAME_SLOT:
			viewer.rename_slot();
			break;
		case SKELETON_VIEWER_DUPLICATE_SLOT:
			viewer.duplicate_slot();
			break;
		case SKELETON_VIEWER_DELETE_SLOT:
			viewer.delete_slot();
			break;
		}
	}

	void editor_panel_skeleton_viewer_t::on_hierarchy_key(ui::input_router_t& router, ui::widget_id_t id, const ui::key_event_t& ev, void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		if (viewer._selected_mask != UINT32_MAX)
			return;

		if (ev.action != ui::key_action_e::press || viewer._selected_slot_index == UINT32_MAX || router.is_popup_scope_active())
			return;

		const bool ctrl = editor_input_util_t::is_primary_modifier_down();

		if (ev.key == static_cast<u16>(input_code_e::key_delete) || (!ctrl && ev.key == static_cast<u16>(input_code_e::key_x)))
			viewer.delete_slot();
		else if (ev.key == static_cast<u16>(input_code_e::key_d) && ctrl)
			viewer.duplicate_slot();
	}

	void editor_panel_skeleton_viewer_t::refresh_joint_visibility()
	{
		for (const u32 index : _skeleton.evaluation_order)
		{
			joint_row_t& row		  = _joint_rows[index];
			const u32	 parent_index = _skeleton.joints[index].parent_index;

			row.visible = parent_index == SKELETON_JOINT_NO_PARENT || (_joint_rows[parent_index].visible && _joint_rows[parent_index].expanded);
			_ui->get_tree().set_visible(row.root, row.visible);
		}

		for (u32 i = 0; i < _skeleton.slots.size(); ++i)
		{
			joint_row_t& row = _joint_rows[_skeleton.joints.size() + i];

			const bool parent_visible = row.joint_index == SKELETON_JOINT_NO_PARENT || (_joint_rows[row.joint_index].visible && _joint_rows[row.joint_index].expanded);
			row.visible				  = _selected_mask == UINT32_MAX && parent_visible;
			_ui->get_tree().set_visible(row.root, row.visible);
		}

		refresh_joint_backgrounds();
	}

	bool editor_panel_skeleton_viewer_t::get_joint_world_transform(u32 joint_index, mat4x3_t& transform) const
	{
		if (joint_index == SKELETON_JOINT_NO_PARENT)
			return false;

		world_t&						   world = editor_world_controller_t::get().get_editor_world(_world)->get_world();
		const component_system_skeleton_t* pose	 = world.get_component_table(type_id_t<component_system_skeleton_t>::value).find_as_const<component_system_skeleton_t>(_display_entity);

		if (pose == nullptr)
			return false;

		resource_manager_t&		  resources = resource_manager_t::get();
		const skeleton_runtime_t* skeleton	= resources.find_runtime<skeleton_runtime_t>(pose->skeleton);

		if (skeleton == nullptr)
			return false;

		const auto*					 bind  = resources.get_memory().get<mat4x3_t>(skeleton->bind_global_pose);
		const span_t<const mat4x3_t> bones = world.get_animation_processor().get_skinning_matrices(pose->skinning_matrices);

		transform = world.calculate_entity_abs_matrix(_display_entity) * bones.data[joint_index] * bind[joint_index];

		return true;
	}

	bool editor_panel_skeleton_viewer_t::get_slot_gizmo_target(editor_gizmo_target_t& target)
	{
		if (_selected_mask != UINT32_MAX || _selected_slot_index == UINT32_MAX)
			return false;

		const skeleton_slot_def_t& slot	  = _skeleton.slots[_selected_slot_index];
		mat4x3_t				   parent = mat4x3_t::identity;

		if (!get_joint_world_transform(slot.slot_joint_index, parent))
			return false;

		vec3f_t position = vec3f_t::zero;
		quat_t	rotation = quat_t::identity;
		vec3f_t scale	 = vec3f_t::one;

		parent.decompose(position, rotation, scale);
		target.position		 = parent * slot.local_position;
		target.rotation		 = (rotation * slot.local_rotation).normalized();
		target.prev_position = target.position;
		target.prev_rotation = target.rotation;
		target.generation	 = _slot_generation;

		return true;
	}

	bool editor_panel_skeleton_viewer_t::begin_slot_gizmo()
	{
		if (_slot_position_field.is_editing() || _slot_rotation_field.is_editing() || _slot_preview_scale_field.is_editing())
			return false;

		const skeleton_slot_def_t& slot = _skeleton.slots[_selected_slot_index];

		if (!get_joint_world_transform(slot.slot_joint_index, _slot_parent_transform))
			return false;

		vec3f_t position = vec3f_t::zero;
		vec3f_t scale	 = vec3f_t::one;

		_slot_parent_transform.decompose(position, _slot_parent_rotation, scale);
		_slot_initial_position		= slot.local_position;
		_slot_initial_rotation		= slot.local_rotation;
		_slot_initial_preview_scale = slot.preview_scale;
		_slot_initial_absolute		= mat4x3_t::transform(_slot_parent_transform * slot.local_position, (_slot_parent_rotation * slot.local_rotation).normalized(), vec3f_t::one);
		on_slot_fields_edit_submitted(this);
		_slot_gizmo_active = editor_command_skeleton_edit_t::begin(*this);

		return _slot_gizmo_active;
	}

	void editor_panel_skeleton_viewer_t::update_slot_gizmo(const mat4x3_t& delta)
	{
		BRC_ASSERT(_slot_gizmo_active);

		skeleton_slot_def_t&				  slot	   = _skeleton.slots[_selected_slot_index];
		const mat4x3_t						  absolute = delta * _slot_initial_absolute;
		const editor_transform_control_type_e control  = editor_world_controller_t::get().get_editor_world(_world)->get_edit_context().get_transform_control_type();

		bool identity_delta = true;

		for (u32 i = 0; i < 12; ++i)
			identity_delta &= delta[i] == mat4x3_t::identity[i];

		if (identity_delta)
		{
			slot.local_position = _slot_initial_position;
			slot.local_rotation = _slot_initial_rotation;
			slot.preview_scale	= _slot_initial_preview_scale;
		}
		else if (control == editor_transform_control_type_e::move)
			slot.local_position = _slot_parent_transform.to_linear3x3().inversed() * (absolute.get_translation() - _slot_parent_transform.get_translation());
		else
		{
			vec3f_t position = vec3f_t::zero;
			quat_t	rotation = quat_t::identity;
			vec3f_t scale	 = vec3f_t::one;

			absolute.decompose(position, rotation, scale);

			if (control == editor_transform_control_type_e::scale)
				slot.preview_scale = _slot_initial_preview_scale * scale;
			else
				slot.local_rotation = (_slot_parent_rotation.inverse() * rotation).normalized();
		}

		refresh_slot_fields();
	}

	void editor_panel_skeleton_viewer_t::commit_slot_gizmo()
	{
		_slot_gizmo_active = false;
		editor_command_skeleton_edit_t::submit(*this, "Skeleton Transform Slot", false);
		refresh_slot_fields();
	}

	void editor_panel_skeleton_viewer_t::cancel_slot_gizmo()
	{
		BRC_ASSERT(_slot_gizmo_active);

		skeleton_slot_def_t& slot = _skeleton.slots[_selected_slot_index];

		slot.local_position = _slot_initial_position;
		slot.local_rotation = _slot_initial_rotation;
		slot.preview_scale	= _slot_initial_preview_scale;
		_slot_gizmo_active	= false;
		editor_command_skeleton_edit_t::cancel(*this);
		refresh_slot_fields();
	}

	void editor_panel_skeleton_viewer_t::on_slot_fields_edit_begin(void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		editor_world_controller_t::get().get_editor_world(viewer._world)->cancel_gizmo_action();
		++viewer._slot_generation;

		if (viewer._selected_slot_index != UINT32_MAX && !viewer._slot_fields_edit_active)
			viewer._slot_fields_edit_active = editor_command_skeleton_edit_t::begin(viewer);
	}

	void editor_panel_skeleton_viewer_t::on_slot_fields_edit_submitted(void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		if (!viewer._slot_fields_edit_active)
			return;

		viewer._slot_fields_edit_active = false;
		editor_command_skeleton_edit_t::submit(viewer, "Skeleton Edit Slot Property", false);
	}

	void editor_panel_skeleton_viewer_t::on_slot_fields_edited(void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		skeleton_slot_def_t&			slot   = viewer._skeleton.slots[viewer._selected_slot_index];

		slot.local_position = viewer._slot_position_field.get_value();
		slot.local_rotation = viewer._slot_rotation_field.get_value();
		slot.preview_scale	= viewer._slot_preview_scale_field.get_value();
	}

	void editor_panel_skeleton_viewer_t::init_joint_hierarchy()
	{
		ui::layout_tree_t&	  tree	= _ui->get_tree();
		const editor_theme_t& theme = editor_theme_t::get();

		_joint_list_area = _ui->allocate_widget();
		_ui->set_widget_debug_name(_joint_list_area, "skeleton_joint_hierarchy");
		tree.attach(_hierarchy_fold.get_body(), _joint_list_area);

		ui::layout_in_t& list_in = tree.in(_joint_list_area);
		list_in.size_mode_x		 = ui::axis_mode_e::parent_relative;
		list_in.size_mode_y		 = ui::axis_mode_e::sum_children;
		list_in.size_value		 = {1.0f, 1.0f};
		list_in.flow			 = ui::flow_e::column;
		list_in.child_spacing	 = 0.0f;
		list_in.child_margins	 = {0.0f, 0.0f, 0.0f, 0.0f};

		const ui::vg_rect_paint_t list_rect{
			.fill_color_a = theme.color_frame,
			.fill_color_b = theme.color_frame,
		};

		_ui->get_paint().set_rect(_joint_list_area, list_rect);
		_ui->get_input().set_listener(_right_content, {.on_key = on_hierarchy_key, .user_data = this});
	}

	void editor_panel_skeleton_viewer_t::refresh_joint_hierarchy()
	{
		if (_ui == nullptr)
			return;

		if (_selected_slot_index != UINT32_MAX)
			_selected_joints.resize(0);
		else if (_selected_joint_index != SKELETON_JOINT_NO_PARENT && _selected_joints.empty())
			_selected_joints.push_back(_selected_joint_index);

		_joint_selection_anchor = _selected_joint_index;
		refresh_mask_button();
		refresh_slot_entities();

		frame_vector_t<u8> expanded = {};

		expanded.reserve(_joint_rows.size());

		for (const joint_row_t& row : _joint_rows)
		{
			expanded.push_back(row.expanded);
			_ui->deallocate_widget(row.root);
		}

		_joint_visual_order.resize(0);
		_joint_rows.resize(0);
		refresh_slot_fields();

		if (_root_joint_index == SKELETON_JOINT_NO_PARENT)
			return;

		const u32 joint_count = static_cast<u32>(_skeleton.joints.size());
		const u32 row_count	  = joint_count + static_cast<u32>(_skeleton.slots.size());

		_joint_rows.resize(row_count);
		_joint_visual_order.reserve(row_count);

		for (u32 row_index = 0; row_index < row_count; ++row_index)
		{
			joint_row_t& row		  = _joint_rows[row_index];
			const bool	 is_slot	  = row_index >= joint_count;
			const u32	 parent_index = is_slot ? _skeleton.slots[row_index - joint_count].slot_joint_index : _skeleton.joints[row_index].parent_index;

			row.joint_index = is_slot ? parent_index : row_index;
			row.slot_index	= is_slot ? row_index - joint_count : UINT32_MAX;
			row.expanded	= is_slot || row_index >= expanded.size() || expanded[row_index] != 0;

			if (parent_index == SKELETON_JOINT_NO_PARENT)
				continue;

			row.next_sibling					  = _joint_rows[parent_index].first_child;
			_joint_rows[parent_index].first_child = row_index;
		}

		frame_vector_t<u32> pending = {};

		pending.reserve(row_count);

		for (u32 row_index = row_count; row_index != 0; --row_index)
		{
			const joint_row_t& row			= _joint_rows[row_index - 1];
			const u32		   parent_index = row.slot_index == UINT32_MAX ? _skeleton.joints[row.joint_index].parent_index : row.joint_index;

			if (parent_index == SKELETON_JOINT_NO_PARENT)
				pending.push_back(row_index - 1);
		}

		while (!pending.empty())
		{
			const u32 row_index = pending.back();

			pending.pop_back();
			_joint_visual_order.push_back(row_index);
			create_joint_row(row_index);

			for (u32 child_index = _joint_rows[row_index].first_child; child_index != SKELETON_JOINT_NO_PARENT; child_index = _joint_rows[child_index].next_sibling)
			{
				_joint_rows[child_index].depth = _joint_rows[row_index].depth + 1;
				pending.push_back(child_index);
			}
		}

		refresh_joint_visibility();

		if (_selected_mask == UINT32_MAX && _selected_slot_index != UINT32_MAX)
			_ui->get_input().set_focus(_joint_rows[joint_count + _selected_slot_index].root, false);
		else if (_selected_joint_index != SKELETON_JOINT_NO_PARENT)
			_ui->get_input().set_focus(_joint_rows[_selected_joint_index].root, false);
	}

	void editor_panel_skeleton_viewer_t::create_joint_row(u32 joint_index)
	{
		ui::layout_tree_t&	  tree	  = _ui->get_tree();
		ui::paint_layer_t&	  paint	  = _ui->get_paint();
		const editor_theme_t& theme	  = editor_theme_t::get();
		joint_row_t&		  row	  = _joint_rows[joint_index];
		const bool			  is_slot = row.slot_index != UINT32_MAX;

		row.root = _ui->allocate_widget();
		_ui->set_widget_debug_name(row.root, "skeleton_joint_row");
		tree.attach(_joint_list_area, row.root);
		tree.draw_order(row.root) = tree.draw_order(_joint_list_area) + 1;

		ui::layout_in_t& row_in = tree.in(row.root);

		row_in.flags |= ui::wf_input | ui::wf_focusable;
		row_in.size_mode_x	 = ui::axis_mode_e::parent_relative;
		row_in.size_mode_y	 = ui::axis_mode_e::fixed;
		row_in.size_value	 = {1.0f, theme.item_height};
		row_in.flow			 = ui::flow_e::row;
		row_in.child_spacing = theme.item_spacing * 0.5f;
		row_in.child_margins = {0.0f, theme.margin_horizontal, 0.0f, theme.margin_horizontal + static_cast<f32>(row.depth) * theme.indent_horizontal * 2.0f};

		const ui::listener_bundle_t row_listener{
			.on_click		 = on_joint_row_clicked,
			.on_double_click = on_joint_row_double_clicked,
			.user_data		 = this,
		};

		_ui->get_input().set_listener(row.root, row_listener);

		row.fold_icon = _ui->allocate_widget();
		_ui->set_widget_debug_name(row.fold_icon, "skeleton_joint_fold");
		tree.attach(row.root, row.fold_icon);

		ui::layout_in_t& icon_in = tree.in(row.fold_icon);

		icon_in.pos_mode_y	= ui::pos_mode_e::relative_in_parent;
		icon_in.pos_value.y = 0.5f;
		icon_in.anchor_y	= ui::anchor_e::center;
		icon_in.size_mode_x = ui::axis_mode_e::fixed;
		icon_in.size_mode_y = ui::axis_mode_e::fixed;
		icon_in.size_value	= {theme.item_height, theme.item_height};

		row.fold_icon_text = _ui->allocate_widget();
		_ui->set_widget_debug_name(row.fold_icon_text, "skeleton_joint_fold_icon");
		tree.attach(row.fold_icon, row.fold_icon_text);
		tree.draw_order(row.fold_icon_text) = tree.draw_order(row.root) + 1;

		ui::layout_in_t& icon_text_in = tree.in(row.fold_icon_text);

		icon_text_in.pos_mode_x	 = ui::pos_mode_e::relative_in_parent;
		icon_text_in.pos_mode_y	 = ui::pos_mode_e::relative_in_parent;
		icon_text_in.pos_value	 = {0.5f, 0.5f};
		icon_text_in.anchor_x	 = ui::anchor_e::center;
		icon_text_in.anchor_y	 = ui::anchor_e::center;
		icon_text_in.size_mode_x = ui::axis_mode_e::fixed;
		icon_text_in.size_mode_y = ui::axis_mode_e::fixed;

		if (is_slot)
		{
			_ui->set_widget_text(row.fold_icon_text, ICON_CUBE);

			paint.set_text(row.fold_icon_text,
						   _ui->widget_text(row.fold_icon_text),
						   _ui->widget_text_len(row.fold_icon_text),
						   {
							   .font		 = theme.font_icons,
							   .color		 = theme.color_accent_green,
							   .point_size	 = theme.icon_default_px_size,
							   .raster_mode	 = editor_text_rasterization_t::get_rasterization_type(),
							   .tight_bounds = true,
						   });
		}
		else
			editor_misc_widgets_t::set_tree_fold_icon(*_ui, row.fold_icon_text, row.first_child != SKELETON_JOINT_NO_PARENT, row.expanded, theme.color_text1);

		if (!is_slot)
		{
			row.mask_box = _ui->allocate_widget();
			tree.attach(row.root, row.mask_box);
			tree.draw_order(row.mask_box) = tree.draw_order(row.root) + 1;
			_ui->set_widget_debug_name(row.mask_box, "skeleton_mask_joint");

			ui::layout_in_t& box = tree.in(row.mask_box);
			box.flags			 = ui::wf_input | ui::wf_focusable | ui::wf_key_click;
			box.size_mode_x		 = ui::axis_mode_e::fixed;
			box.size_mode_y		 = ui::axis_mode_e::fixed;
			box.size_value		 = {theme.checkbox_size, theme.checkbox_size};
			box.pos_mode_y		 = ui::pos_mode_e::relative_in_parent;
			box.pos_value.y		 = 0.5f;
			box.anchor_y		 = ui::anchor_e::center;

			ui::vg_rect_paint_t rect = {};
			rect.outline_thickness	 = theme.outline_thickness;
			rect.rounding			 = theme.item_rounding;
			rect.rounding_segs		 = 4;
			paint.set_rect(row.mask_box, rect);
			paint.set_hover_color(row.mask_box, theme.color_accent1_subtle_hover);
			paint.set_focus_color(row.mask_box, theme.color_accent1_dim);
			_ui->get_input().set_listener(row.mask_box, {.on_click = on_mask_joint_clicked, .user_data = this});

			row.mask_mark = _ui->allocate_widget();
			tree.attach(row.mask_box, row.mask_mark);
			ui::layout_in_t& mark = tree.in(row.mask_mark);
			mark.pos_mode_x		  = ui::pos_mode_e::relative_in_parent;
			mark.pos_mode_y		  = ui::pos_mode_e::relative_in_parent;
			mark.pos_value		  = {0.5f, 0.5f};
			mark.anchor_x		  = ui::anchor_e::center;
			mark.anchor_y		  = ui::anchor_e::center;
			_ui->set_widget_text(row.mask_mark, ICON_CHECK);

			paint.set_text(row.mask_mark,
						   _ui->widget_text(row.mask_mark),
						   _ui->widget_text_len(row.mask_mark),
						   {
							   .font		 = theme.font_icons,
							   .color		 = theme.color_text0,
							   .point_size	 = theme.text_small_px_size,
							   .raster_mode	 = editor_text_rasterization_t::get_rasterization_type(),
							   .tight_bounds = true,
						   });
		}

		row.label = _ui->allocate_widget();
		_ui->set_widget_debug_name(row.label, "skeleton_joint_name");
		tree.attach(row.root, row.label);
		tree.draw_order(row.label) = tree.draw_order(row.root) + 1;

		ui::layout_in_t& label_in = tree.in(row.label);

		label_in.pos_mode_y	 = ui::pos_mode_e::relative_in_parent;
		label_in.pos_value.y = 0.5f;
		label_in.anchor_y	 = ui::anchor_e::center;
		label_in.size_mode_x = ui::axis_mode_e::fill;
		label_in.size_mode_y = ui::axis_mode_e::fixed;

		const char* label = is_slot ? _skeleton.slots[row.slot_index].slot_name : _skeleton.joints[row.joint_index].name.c_str();

		_ui->set_widget_text(row.label, label[0] == '\0' ? (is_slot ? "Slot" : "Unnamed Joint") : label);
		paint.set_text(row.label,
					   _ui->widget_text(row.label),
					   _ui->widget_text_len(row.label),
					   {
						   .font		= theme.font_default,
						   .color		= theme.color_text0,
						   .point_size	= theme.text_default_px_size,
						   .raster_mode = editor_text_rasterization_t::get_rasterization_type(),
					   });
	}

	void editor_panel_skeleton_viewer_t::refresh_joint_backgrounds()
	{
		frame_vector_t<u8> selected = {};
		selected.resize(_skeleton.joints.size(), 0);

		for (const u32 joint : _selected_joints)
			selected[joint] = 1;

		u32 visible_index = 0;

		for (const u32 row_index : _joint_visual_order)
		{
			const joint_row_t& row = _joint_rows[row_index];

			if (!row.visible)
				continue;

			const bool				is_selected = row.slot_index == UINT32_MAX ? selected[row.joint_index] != 0 : row.slot_index == _selected_slot_index;
			editor_tree_row_style_e style		= (visible_index++ & 1u) != 0 ? editor_tree_row_style_e::odd : editor_tree_row_style_e::even;

			if (is_selected)
				style = editor_tree_row_style_e::selected_focused;

			editor_misc_widgets_t::set_tree_row_background(*_ui, row.root, style);
		}
	}

	void editor_panel_skeleton_viewer_t::toggle_joint_fold(u32 joint_index)
	{
		joint_row_t& row = _joint_rows[joint_index];

		if (row.first_child == SKELETON_JOINT_NO_PARENT)
			return;

		const editor_theme_t& theme = editor_theme_t::get();

		row.expanded = !row.expanded;
		editor_misc_widgets_t::set_tree_fold_icon(*_ui, row.fold_icon_text, true, row.expanded, theme.color_text1);
		refresh_joint_visibility();
	}

	void editor_panel_skeleton_viewer_t::on_joint_row_clicked(ui::input_router_t& router, ui::widget_id_t id, const vec2f_t& pos, ui::mouse_button_e button, void* user_data)
	{
		if (button != ui::mouse_button_e::left && button != ui::mouse_button_e::right)
			return;

		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		const auto						row	   = std::find_if(viewer._joint_rows.begin(), viewer._joint_rows.end(), [id](const joint_row_t& value) { return value.root == id; });

		BRC_ASSERT(row != viewer._joint_rows.end());

		const ui::layout_out_t& fold = viewer._ui->get_tree().out(row->fold_icon);
		const rectf_t			fold_bounds{fold.pos.x, fold.pos.y, fold.size.x, fold.size.y};

		if (button == ui::mouse_button_e::left && row->first_child != SKELETON_JOINT_NO_PARENT && fold_bounds.contains(pos))
		{
			viewer.toggle_joint_fold(static_cast<u32>(row - viewer._joint_rows.begin()));

			return;
		}

		const bool left	 = button == ui::mouse_button_e::left;
		const bool shift = left && (process_t::is_key_down(input_code_e::key_lshift) || process_t::is_key_down(input_code_e::key_rshift));
		const bool ctrl	 = left && (editor_input_util_t::is_primary_modifier_down());

		viewer.select_row(static_cast<u32>(row - viewer._joint_rows.begin()), shift, ctrl);

		if (button == ui::mouse_button_e::right && viewer._selected_mask == UINT32_MAX)
			viewer.open_row_menu(pos);
	}

	void editor_panel_skeleton_viewer_t::on_joint_row_double_clicked(ui::input_router_t& router, ui::widget_id_t id, const vec2f_t& pos, ui::mouse_button_e button, void* user_data)
	{
		if (button != ui::mouse_button_e::left)
			return;

		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		const auto						row	   = std::find_if(viewer._joint_rows.begin(), viewer._joint_rows.end(), [id](const joint_row_t& value) { return value.root == id; });

		BRC_ASSERT(row != viewer._joint_rows.end());

		viewer.toggle_joint_fold(static_cast<u32>(row - viewer._joint_rows.begin()));
	}

	void editor_panel_skeleton_viewer_t::apply_pane_split()
	{
		if (_ui != nullptr)
			_ui->get_tree().in(_left_pane).size_value.x = _pane_split;
	}

	void editor_panel_skeleton_viewer_t::on_assets_action(editor_asset_manager_t& asset_manager, editor_asset_action_e action, span_t<const sid_t> asset_ids, void* user_data)
	{
		if (action != editor_asset_action_e::deleted)
			return;

		editor_panel_skeleton_viewer_t& panel			 = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		bool							skeleton_deleted = false;

		for (size_t i = 0; i < asset_ids.size; ++i)
		{
			if (asset_ids.data[i] == panel._skeleton_guid)
			{
				skeleton_deleted = true;
				break;
			}
		}

		if (!skeleton_deleted)
			return;

		editor_world_t& editor_world = *editor_world_controller_t::get().get_editor_world(panel._world);

		if (panel._rename_slot_index != UINT32_MAX || panel._mask_name_edit_active)
		{
			editor_popup_controller_t::find(*panel._ui)->close_popup();
			panel._rename_slot_index	 = UINT32_MAX;
			panel._mask_name_edit_active = false;
		}

		if (panel._row_menu_open)
			editor_action_menu_controller_t::find(*panel._ui)->close_action_menu();

		editor_world.cancel_gizmo_action();
		editor_command_skeleton_edit_t::cancel(panel);
		editor_command_system_t::get().clear_user_data(&panel);
		panel._slot_fields_edit_active = false;

		panel._selected_joint_index = SKELETON_JOINT_NO_PARENT;
		panel._selected_slot_index	= UINT32_MAX;
		++panel._slot_generation;

		panel._skeleton_guid	= NULL_SID;
		panel._selected_mask	= UINT32_MAX;
		panel._preview_mask		= UINT32_MAX;
		panel._skeleton			= {};
		panel._root_joint_index = UINT32_MAX;
		panel._asset_name.resize(0);
		panel.set_sub_item_id(NULL_SID);
		panel.refresh_slot_fields();

		editor_surface_controller_t::get().request_close_panel(&panel);
	}

	ui::widget_id_t editor_panel_skeleton_viewer_t::append_property_value_row(const char* label)
	{
		const editor_property_row_t row = editor_misc_widgets_t::make_property_row_with_label(*_ui, _skeleton_fold.get_body(), label);

		return editor_misc_widgets_t::make_property_value_label(*_ui, row.right);
	}

	void editor_panel_skeleton_viewer_t::on_preview_mesh_edited(void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		on_slot_fields_edit_submitted(&viewer);

		if (!editor_command_skeleton_edit_t::begin(viewer))
		{
			viewer._preview_mesh = viewer._skeleton.preview_mesh;
			viewer.refresh_preview_mesh_reference();
			return;
		}

		viewer._skeleton.preview_mesh = viewer._preview_mesh;
		editor_command_skeleton_edit_t::submit(viewer, "Skeleton Preview Mesh", false);
		viewer.create_display_entity();
	}

	void editor_panel_skeleton_viewer_t::on_world_tick(world_t& world, f32 delta_time, void* user_data)
	{
		editor_panel_skeleton_viewer_t& viewer = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);

		component_system_skeleton_t* pose		  = viewer._display_entity == NULL_ENTITY_ID ? nullptr : world.get_component_table<component_system_skeleton_t>().find_as<component_system_skeleton_t>(viewer._display_entity);
		const u32					 motion_joint = viewer._skeleton.motion_joint_index == SKELETON_JOINT_NO_PARENT ? viewer._skeleton.root_joint_index : viewer._skeleton.motion_joint_index;

		if (pose != nullptr && pose->motion_joint_index != motion_joint)
		{
			mat4x3_t reference = viewer._skeleton.joints[motion_joint].local;

			for (u32 parent = viewer._skeleton.joints[motion_joint].parent_index; parent != SKELETON_JOINT_NO_PARENT; parent = viewer._skeleton.joints[parent].parent_index)
				reference = viewer._skeleton.joints[parent].local * reference;

			const vec3f_t position = viewer._skeleton.skinning_transform * reference.get_translation();

			pose->motion_reference_position = {position.x, position.z};
			pose->motion_joint_index		= motion_joint;
			pose->needs_evaluation			= true;
		}

		if (viewer._preview_animation != NULL_RESOURCE_HANDLE && viewer._display_entity != NULL_ENTITY_ID)
		{
			auto&					   player	 = *world.get_component_table<component_animation_player_t>().find_as<component_animation_player_t>(viewer._display_entity);
			const animation_runtime_t* animation = resource_manager_t::get().find_runtime<animation_runtime_t>(viewer._preview_animation);

			if (animation != nullptr && animation->duration > 0.0f)
			{
				if (viewer._is_animation_playing && viewer._preview_ratio != player.scrub_ratio)
				{
					viewer._is_animation_playing = false;
					viewer.refresh_animation_controls();
				}

				if (viewer._is_animation_playing)
					viewer._preview_slider.set_value(math::fmodf(viewer._preview_ratio + delta_time / animation->duration, 1.0f));

				if (player.scrub_ratio != viewer._preview_ratio)
				{
					player.scrub_ratio = viewer._preview_ratio;
					char time[32]	   = {};
					std::snprintf(time, sizeof(time), "%.2f s", player.scrub_ratio * animation->duration);
					viewer._ui->set_widget_text(viewer._preview_time, time);
				}
			}
		}

		viewer.update_slot_entity_transforms(world);
		viewer.draw_skeleton(world);
	}

	void editor_panel_skeleton_viewer_t::on_split_border_drag(editor_split_border_t& border, const vec2f_t& pos, const vec2f_t& delta, void* user_data)
	{
		editor_panel_skeleton_viewer_t& panel = *static_cast<editor_panel_skeleton_viewer_t*>(user_data);
		const ui::layout_out_t&			out	  = panel._ui->get_tree().out(panel._root);

		panel._pane_split = math::clamp((pos.x - out.pos.x) / out.size.x, SKELETON_VIEWER_PANE_SPLIT_MIN, SKELETON_VIEWER_PANE_SPLIT_MAX);
		panel.apply_pane_split();
	}
}
