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

#pragma once

#include "editor/editor_exports.hpp"

#include "editor/ui/editor_payload_type.hpp"
#include "editor/world/editor_world_handle.hpp"
#include <brc/core/data/string.hpp>
#include <brc/core/data/vector.hpp>
#include <brc/core/io/assert.hpp>
#include <brc/core/math/vec2i16.hpp>
#include <brc/core/math/vec2u16.hpp>
#include <brc/core/runtime/world/ecs_defs.hpp>
#include <brc/core/runtime/ui/ui_common.hpp>

namespace brc
{
	struct editor_surface_t;
	struct window_runtime_t;
	namespace ui
	{
		class ui_context_t;
	}

	struct editor_payload_t
	{
		const char*			  text		 = nullptr;
		void*				  user_ptr	 = nullptr;
		vec2i16_t			  pos		 = vec2i16_t::zero;
		vec2u16_t			  size_value = {};
		editor_payload_type_e type		 = editor_payload_type_e::panel;
	};

	struct editor_entity_payload_t
	{
		editor_world_handle_t world	 = {};
		entity_id_t			  entity = NULL_ENTITY_ID;
	};

	using editor_payload_listener_fn  = bool (*)(const editor_payload_t& payload, void* user_data);
	using editor_payload_tick_fn	  = void (*)(const editor_payload_t& payload, const vec2i16_t& abs_mouse_pos, void* user_data);
	using editor_payload_end_fn		  = void (*)(const editor_payload_t& payload, void* user_data);
	using editor_payload_unhandled_fn = void (*)(const editor_payload_t& payload, void* user_data);

	class BRC_EDITOR_API editor_payload_controller_t final
	{
	public:
		editor_payload_controller_t()											   = default;
		~editor_payload_controller_t()											   = default;
		editor_payload_controller_t(const editor_payload_controller_t&)			   = delete;
		editor_payload_controller_t& operator=(const editor_payload_controller_t&) = delete;

		// -----------------------------------------------------------------------------
		// lifetime
		// -----------------------------------------------------------------------------

		void init(editor_surface_t& surface);
		void uninit();
		void tick();

		// -----------------------------------------------------------------------------
		// impl
		// -----------------------------------------------------------------------------

		void create_payload(const char* text, editor_payload_type_e type, void* user_ptr, vec2u16_t size_value = {});
		void register_listener(editor_payload_listener_fn fn, editor_payload_tick_fn tick_fn, editor_payload_end_fn end_fn, void* user_data);
		void unregister_listener(void* user_data);
		void set_unhandled_listener(editor_payload_unhandled_fn fn, void* user_data);
		bool drop_payload();
		void cancel_payload();

		// -----------------------------------------------------------------------------
		// accessors
		// -----------------------------------------------------------------------------

		inline bool is_payload_active() const
		{
			return _active;
		}

		inline editor_payload_type_e get_type() const
		{
			return _type;
		}

		inline void* get_user_ptr() const
		{
			return _user_ptr;
		}

		static inline editor_payload_controller_t& get()
		{
			return *s_instance;
		}

	private:
		struct listener_t
		{
			editor_payload_listener_fn fn		 = nullptr;
			editor_payload_tick_fn	   tick_fn	 = nullptr;
			editor_payload_end_fn	   end_fn	 = nullptr;
			void*					   user_data = nullptr;
		};

		bool			 is_any_mouse_down() const;
		editor_payload_t make_payload(const vec2i16_t& pos) const;
		void			 tick_listeners(const editor_payload_t& payload, const vec2i16_t& pos);
		void			 end_listeners(const editor_payload_t& payload);
		void			 set_visible(bool visible);
		void			 follow_cursor();

	private:
		vector_t<listener_t>		_listeners			 = {};
		window_runtime_t*			_runtime			 = nullptr;
		ui::ui_context_t*			_ui					 = nullptr;
		string_t					_text				 = {};
		void*						_user_ptr			 = nullptr;
		void*						_unhandled_user_data = nullptr;
		editor_payload_unhandled_fn _unhandled_fn		 = nullptr;
		vec2u16_t					_size_value			 = {};
		editor_payload_type_e		_type				 = editor_payload_type_e::panel;
		ui::widget_id_t				_frame				 = NULL_WIDGET;
		ui::widget_id_t				_text_widget		 = NULL_WIDGET;
		bool						_active				 = false;
		bool						_mouse_was_down		 = false;

		static editor_payload_controller_t* s_instance;
	};
}
