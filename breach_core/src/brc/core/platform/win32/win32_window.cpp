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
#include "core/platform/executable_util.hpp"
#include "core/common/hashing.hpp"
#include "core/io/assert.hpp"
#include "core/io/log.hpp"
#include "core/input/input_mappings.hpp"
#include "core/platform/common_window.hpp"
#include <tracy/Tracy.hpp>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <shellscalingapi.h>
#include <objbase.h>
#include <windowsx.h>
#include <hidusage.h>

namespace
{
	struct win32_fullscreen_restore_t
	{
		HWND				hwnd	  = nullptr;
		WINDOWPLACEMENT		placement = {};
		LONG_PTR			style	  = 0;
		LONG_PTR			ex_style  = 0;
		brc::window_style_e brc_style = brc::window_style_e::app_window;
	};

#define BRC_WINDOW_CLASS "BreachWindow"

	struct mouse_button_t
	{
		u16	   code;
		USHORT raw_down;
		USHORT raw_up;
		UINT   down;
		UINT   double_click;
		UINT   up;
	};

	constexpr mouse_button_t MOUSE_BUTTONS[] = {
		{BRC_MOUSE_0, RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_LEFT_BUTTON_UP, WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, WM_LBUTTONUP},
		{BRC_MOUSE_1, RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP, WM_RBUTTONDOWN, WM_RBUTTONDBLCLK, WM_RBUTTONUP},
		{BRC_MOUSE_2, RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP, WM_MBUTTONDOWN, WM_MBUTTONDBLCLK, WM_MBUTTONUP},
		{BRC_MOUSE_3, RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP, WM_XBUTTONDOWN, WM_XBUTTONDBLCLK, WM_XBUTTONUP},
		{BRC_MOUSE_4, RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP, WM_XBUTTONDOWN, WM_XBUTTONDBLCLK, WM_XBUTTONUP},
	};

	bool									  g_key_down_map[256]		= {};
	bool									  g_com_initialized			= false;
	brc::window_cursor_state_e				  g_cursor_state			= brc::window_cursor_state_e::arrow;
	HWND									  g_raw_input_target		= nullptr;
	HWND									  g_activation_mouse_target = nullptr;
	u16										  g_activation_button		= BRC_KEY_UNKNOWN;
	brc::vector_t<win32_fullscreen_restore_t> g_fullscreen_restores		= {};

	void register_raw_input_target(HWND hwnd)
	{
		if (g_raw_input_target == hwnd)
			return;

		RAWINPUTDEVICE devices[] = {
			{HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_MOUSE, RIDEV_INPUTSINK, hwnd},
			{HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_KEYBOARD, RIDEV_INPUTSINK, hwnd},
		};

		if (!RegisterRawInputDevices(devices, std::size(devices), sizeof(RAWINPUTDEVICE)))
		{
			BRC_ERR("failed to register raw input, Windows error {0}", GetLastError());
			return;
		}

		g_raw_input_target = hwnd;
	}

	LPCTSTR cursor_id_from_state(brc::window_cursor_state_e state)
	{
		switch (state)
		{
		case brc::window_cursor_state_e::arrow:
			return IDC_ARROW;
		case brc::window_cursor_state_e::hand:
			return IDC_HAND;
		case brc::window_cursor_state_e::resize_hr:
			return IDC_SIZEWE;
		case brc::window_cursor_state_e::resize_vt:
			return IDC_SIZENS;
		case brc::window_cursor_state_e::resize_nwse:
			return IDC_SIZENWSE;
		case brc::window_cursor_state_e::resize_nesw:
			return IDC_SIZENESW;
		case brc::window_cursor_state_e::caret:
			return IDC_IBEAM;
		}

		return IDC_ARROW;
	}

	void apply_cursor_state()
	{
		::SetCursor(::LoadCursor(nullptr, cursor_id_from_state(g_cursor_state)));
	}

	void apply_cursor_confinement(HWND hwnd, brc::window_cursor_confinement_e confinement, const brc::vec2i16_t& confinement_position)
	{
		if (confinement == brc::window_cursor_confinement_e::none)
		{
			ClipCursor(nullptr);
			return;
		}

		if (confinement == brc::window_cursor_confinement_e::window)
		{
			RECT clip_rect{};
			GetWindowRect(hwnd, &clip_rect);
			ClipCursor(&clip_rect);
			return;
		}

		POINT cursor_pos = {};

		if (confinement == brc::window_cursor_confinement_e::pointer)
		{
			GetCursorPos(&cursor_pos);
		}
		else
		{
			if (confinement == brc::window_cursor_confinement_e::center)
			{
				RECT client_rect{};
				GetClientRect(hwnd, &client_rect);
				cursor_pos.x = (client_rect.left + client_rect.right) / 2;
				cursor_pos.y = (client_rect.top + client_rect.bottom) / 2;
			}
			else
			{
				cursor_pos.x = confinement_position.x;
				cursor_pos.y = confinement_position.y;
			}

			ClientToScreen(hwnd, &cursor_pos);
		}

		const RECT clip_rect = {
			cursor_pos.x,
			cursor_pos.y,
			cursor_pos.x + 1,
			cursor_pos.y + 1,
		};

		ClipCursor(&clip_rect);
	}

	void apply_cursor_visibility(bool visible)
	{
		static i32 cursor_count = 0;

		if (visible)
		{
			while (cursor_count < 0)
				cursor_count = ShowCursor(TRUE);

			return;
		}

		while (cursor_count >= 0)
			cursor_count = ShowCursor(FALSE);
	}

	static UINT map_numpad_vs_extended(USHORT sc, bool is_extended, UINT fallback_vk)
	{
		switch (sc)
		{
		case 0x47:
			return is_extended ? VK_HOME : VK_NUMPAD7;
		case 0x48:
			return is_extended ? VK_UP : VK_NUMPAD8;
		case 0x49:
			return is_extended ? VK_PRIOR : VK_NUMPAD9;
		case 0x4B:
			return is_extended ? VK_LEFT : VK_NUMPAD4;
		case 0x4C:
			return VK_NUMPAD5; // no extended version
		case 0x4D:
			return is_extended ? VK_RIGHT : VK_NUMPAD6;
		case 0x4F:
			return is_extended ? VK_END : VK_NUMPAD1;
		case 0x50:
			return is_extended ? VK_DOWN : VK_NUMPAD2;
		case 0x51:
			return is_extended ? VK_NEXT : VK_NUMPAD3;
		case 0x52:
			return is_extended ? VK_INSERT : VK_NUMPAD0;
		case 0x53:
			return is_extended ? VK_DELETE : VK_DECIMAL;
		default:
			return fallback_vk;
		}
	}

	u32 get_style(brc::window_style_e style)
	{
		if (style == brc::window_style_e::alpha)
			return WS_POPUP | WS_VISIBLE;

		return WS_OVERLAPPEDWINDOW;
	}

	u32 get_ex_style(brc::window_style_e style, bool always_on_top = false)
	{
		u32 ex_style = static_cast<u32>(WS_EX_APPWINDOW);

		if (style == brc::window_style_e::alpha)
			ex_style |= static_cast<u32>(WS_EX_LAYERED);

		if (always_on_top)
			ex_style |= static_cast<u32>(WS_EX_TOPMOST);

		return ex_style;
	}

	brc::monitor_info_t fetch_monitor_info(HMONITOR monitor)
	{
		MONITORINFOEXA monitor_info = {};
		monitor_info.cbSize			= sizeof(monitor_info);

		if (!GetMonitorInfoA(monitor, &monitor_info))
		{
			BRC_ERR("failed to query monitor, Windows error {0}", GetLastError());
			return {};
		}

		UINT		  dpi_x	 = 96;
		UINT		  dpi_y	 = 96;
		const HRESULT result = GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpi_x, &dpi_y);

		if (FAILED(result))
		{
			BRC_ERR("failed to query monitor DPI, HRESULT {0}", result);
			dpi_x = 96;
		}

		brc::monitor_info_t info = {};
		info.size				 = {static_cast<u16>(monitor_info.rcMonitor.right - monitor_info.rcMonitor.left), static_cast<u16>(monitor_info.rcMonitor.bottom - monitor_info.rcMonitor.top)};
		info.work_size			 = {static_cast<u16>(monitor_info.rcWork.right - monitor_info.rcWork.left), static_cast<u16>(monitor_info.rcWork.bottom - monitor_info.rcWork.top)};
		info.position			 = {static_cast<i16>(monitor_info.rcWork.left), static_cast<i16>(monitor_info.rcWork.top)};
		info.device_hash		 = brc::hashing_t::hash_u64(monitor_info.szDevice);
		info.is_primary			 = (monitor_info.dwFlags & MONITORINFOF_PRIMARY) != 0;
		info.dpi				 = dpi_x;
		info.dpi_scale			 = static_cast<f32>(dpi_x) / 96.0f;
		return info;
	}

	BOOL CALLBACK enumerate_monitors(HMONITOR monitor, HDC dc, LPRECT rect, LPARAM data)
	{
		auto&					  monitors = *reinterpret_cast<brc::vector_t<brc::monitor_info_t>*>(data);
		const brc::monitor_info_t info	   = fetch_monitor_info(monitor);

		if (info.dpi != 0)
			monitors.push_back(info);

		return TRUE;
	}

	brc::vec2u16_t get_outer_size_for_config(const brc::vec2u16_t& client_size, brc::window_style_e style)
	{
		if (style != brc::window_style_e::app_window)
			return client_size;

		RECT window_rect = {0, 0, static_cast<LONG>(client_size.x), static_cast<LONG>(client_size.y)};
		AdjustWindowRect(&window_rect, get_style(style), FALSE);
		return {
			static_cast<u16>(window_rect.right - window_rect.left),
			static_cast<u16>(window_rect.bottom - window_rect.top),
		};
	}

	void configure_alpha_window(HWND hwnd, f32 alpha)
	{
		BRC_ASSERT(alpha >= 0.0f && alpha <= 1.0f);
		const BYTE	   final_alpha = static_cast<BYTE>(alpha * 255.0f);
		const COLORREF color_key   = RGB(1, 1, 1);
		SetLayeredWindowAttributes(hwnd, color_key, final_alpha, LWA_ALPHA | LWA_COLORKEY);
	}

	LRESULT get_borderless_resize_hit_test(HWND hwnd, POINT pt, u16 border_width)
	{
		if (IsZoomed(hwnd))
			return HTCLIENT;

		RECT rect = {};

		if (!GetWindowRect(hwnd, &rect))
		{
			BRC_ERR("failed to query window bounds for resize hit testing: {0}", GetLastError());
			return HTCLIENT;
		}

		const UINT dpi		   = GetDpiForWindow(hwnd);
		const LONG corner_x	   = GetSystemMetricsForDpi(SM_CXFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
		const LONG corner_y	   = GetSystemMetricsForDpi(SM_CYFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
		const bool left		   = pt.x < rect.left + border_width;
		const bool right	   = pt.x >= rect.right - border_width;
		const bool top		   = pt.y < rect.top + border_width;
		const bool bottom	   = pt.y >= rect.bottom - border_width;
		const bool near_left   = pt.x < rect.left + corner_x;
		const bool near_right  = pt.x >= rect.right - corner_x;
		const bool near_top	   = pt.y < rect.top + corner_y;
		const bool near_bottom = pt.y >= rect.bottom - corner_y;

		if ((top && near_left) || (left && near_top))
			return HTTOPLEFT;

		if ((top && near_right) || (right && near_top))
			return HTTOPRIGHT;

		if ((bottom && near_left) || (left && near_bottom))
			return HTBOTTOMLEFT;

		if ((bottom && near_right) || (right && near_bottom))
			return HTBOTTOMRIGHT;

		if (left)
			return HTLEFT;

		if (right)
			return HTRIGHT;

		if (top)
			return HTTOP;

		if (bottom)
			return HTBOTTOM;

		return HTCLIENT;
	}

	bool get_monitor_info(HWND hwnd, MONITORINFO& monitor_info)
	{
		HMONITOR monitor	= MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
		monitor_info.cbSize = sizeof(monitor_info);
		return GetMonitorInfo(monitor, &monitor_info) != FALSE;
	}

	void apply_borderless_maximized_client_rect(HWND hwnd, RECT& rect)
	{
		if (!IsZoomed(hwnd))
			return;

		MONITORINFO monitor_info{};
		if (get_monitor_info(hwnd, monitor_info))
			rect = monitor_info.rcWork;
	}

	void apply_borderless_min_max_info(HWND hwnd, MINMAXINFO& min_max_info)
	{
		MONITORINFO monitor_info{};

		if (!get_monitor_info(hwnd, monitor_info))
			return;

		const RECT& work_rect	 = monitor_info.rcWork;
		const RECT& monitor_rect = monitor_info.rcMonitor;

		min_max_info.ptMaxPosition.x = work_rect.left - monitor_rect.left;
		min_max_info.ptMaxPosition.y = work_rect.top - monitor_rect.top;
		min_max_info.ptMaxSize.x	 = work_rect.right - work_rect.left;
		min_max_info.ptMaxSize.y	 = work_rect.bottom - work_rect.top;
	}

	void handle_raw_keyboard(brc::window_runtime_t& runtime, const RAWKEYBOARD& keyboard)
	{
		const bool extended = (keyboard.Flags & RI_KEY_E0) != 0;
		const bool release	= (keyboard.Flags & RI_KEY_BREAK) != 0;
		USHORT	   scan		= keyboard.MakeCode;

		if (extended)
			scan |= 0xE000;
		else if ((keyboard.Flags & RI_KEY_E1) != 0)
			scan |= 0xE100;

		const UINT mapped = MapVirtualKey(scan, MAPVK_VSC_TO_VK_EX);
		const UINT key	  = map_numpad_vs_extended(keyboard.MakeCode, extended, mapped);

		if (key == 0 || key >= std::size(g_key_down_map))
			return;

		const bool repeat	= g_key_down_map[key];
		g_key_down_map[key] = !release;

		runtime.push_event({
			.value	  = {static_cast<i16>(scan), 0},
			.button	  = static_cast<u16>(key),
			.type	  = brc::window_event_type_e::key,
			.sub_type = release ? brc::window_event_sub_type_e::release : (repeat ? brc::window_event_sub_type_e::repeat : brc::window_event_sub_type_e::press),
		});
	}

	void handle_raw_mouse(brc::window_runtime_t& runtime, const RAWMOUSE& mouse, bool background)
	{
		const HWND hwnd = static_cast<HWND>(runtime.window_handle);
		POINT	   pt	= {};
		GetCursorPos(&pt);
		ScreenToClient(hwnd, &pt);
		runtime.mouse_position = {static_cast<i16>(pt.x), static_cast<i16>(pt.y)};

		const USHORT flags = mouse.usButtonFlags;

		if (flags != 0)
		{
			for (const mouse_button_t& button : MOUSE_BUTTONS)
			{
				const bool activation = g_activation_mouse_target == hwnd && g_activation_button == button.code;

				if ((flags & button.raw_down) != 0 && !activation && !background)
					runtime.push_event({.value = runtime.mouse_position, .button = button.code, .type = brc::window_event_type_e::mouse, .sub_type = brc::window_event_sub_type_e::press});

				if ((flags & button.raw_up) != 0)
				{
					if (activation)
						g_activation_mouse_target = nullptr;

					runtime.push_event({.value = runtime.mouse_position, .button = button.code, .type = brc::window_event_type_e::mouse, .sub_type = brc::window_event_sub_type_e::release});
				}
			}

			if ((flags & RI_MOUSE_WHEEL) != 0)
			{
				const f32 delta = static_cast<f32>(static_cast<i16>(mouse.usButtonData)) / WHEEL_DELTA;
				runtime.push_event({.type = brc::window_event_type_e::wheel, .wheel_delta = delta});
			}
		}

		if (mouse.lLastX != 0 || mouse.lLastY != 0)
			runtime.push_event({.value = {static_cast<i16>(mouse.lLastX), static_cast<i16>(mouse.lLastY)}, .type = brc::window_event_type_e::delta});
	}

	static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM w_param, LPARAM l_param)
	{
		brc::window_runtime_t* runtime = reinterpret_cast<brc::window_runtime_t*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

		if (runtime == nullptr)
			return DefWindowProcA(hwnd, msg, w_param, l_param);

		const bool borderless	  = runtime->style == brc::window_style_e::borderless && !runtime->has_flag(brc::window_runtime_flags_e::fullscreen);
		const bool high_frequency = runtime->has_flag(brc::window_runtime_flags_e::high_frequency_input);
		const bool raw_input	  = high_frequency && hwnd == g_raw_input_target;

		switch (msg)
		{
		case WM_SETCURSOR:
			if (LOWORD(l_param) == HTCLIENT)
			{
				apply_cursor_state();
				return TRUE;
			}

			break;
		case WM_NCCALCSIZE:
			if (borderless)
			{
				if (w_param == TRUE)
				{
					NCCALCSIZE_PARAMS* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(l_param);
					apply_borderless_maximized_client_rect(hwnd, params->rgrc[0]);
				}

				return 0;
			}

			break;
		case WM_NCPAINT:
			if (borderless)
				return 0;

			break;
		case WM_NCACTIVATE:
			if (borderless)
				return TRUE;

			break;
		case WM_MOUSEACTIVATE: {
			const UINT mouse_msg = HIWORD(l_param);

			if (high_frequency && mouse_msg != WM_XBUTTONDOWN && mouse_msg != WM_XBUTTONDBLCLK)
			{
				for (const mouse_button_t& button : MOUSE_BUTTONS)
				{
					if (mouse_msg == button.down || mouse_msg == button.double_click)
					{
						g_activation_mouse_target = hwnd;
						g_activation_button		  = button.code;
						break;
					}
				}
			}

			return MA_ACTIVATE;
		}
		case WM_GETMINMAXINFO:
			if (borderless)
			{
				MINMAXINFO* min_max_info = reinterpret_cast<MINMAXINFO*>(l_param);
				apply_borderless_min_max_info(hwnd, *min_max_info);
				return 0;
			}

			break;
		case WM_NCHITTEST: {
			const LRESULT result = DefWindowProcA(hwnd, msg, w_param, l_param);

			if (result != HTCLIENT || !borderless)
				return result;

			POINT		  pt	 = {GET_X_LPARAM(l_param), GET_Y_LPARAM(l_param)};
			const LRESULT resize = get_borderless_resize_hit_test(hwnd, pt, runtime->resize_border_width);

			if (resize != HTCLIENT)
				return resize;

			if (runtime->client_hit_test_callback == nullptr)
				return result;

			ScreenToClient(hwnd, &pt);

			if (runtime->client_hit_test_callback(*runtime, {static_cast<i16>(pt.x), static_cast<i16>(pt.y)}, runtime->client_hit_test_user_data))
				return HTCAPTION;

			return result;
		}
		case WM_DPICHANGED:
		case WM_DISPLAYCHANGE:
			runtime->monitor_info = fetch_monitor_info(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY));
			runtime->push_event({.type = brc::window_event_type_e::display_change});
			return 0;
		case WM_CLOSE:
			runtime->set_flag(brc::window_runtime_flags_e::close_requested);
			return 0;
		case WM_SHOWWINDOW:
			runtime->is_hidden = w_param == FALSE;
			return 0;
		case WM_KILLFOCUS:
			runtime->set_flag(brc::window_runtime_flags_e::has_focus, false);
			apply_cursor_confinement(hwnd, brc::window_cursor_confinement_e::none, brc::vec2i16_t::zero);
			apply_cursor_visibility(true);
			std::fill_n(g_key_down_map, std::size(g_key_down_map), false);

			if (g_activation_mouse_target == hwnd)
				g_activation_mouse_target = nullptr;

			runtime->push_event({.type = brc::window_event_type_e::focus, .sub_type = brc::window_event_sub_type_e::release});
			return 0;
		case WM_SETFOCUS:
			runtime->set_flag(brc::window_runtime_flags_e::has_focus);

			if (high_frequency)
				register_raw_input_target(hwnd);

			apply_cursor_confinement(hwnd, runtime->cursor_confinement, runtime->cursor_confinement_position);
			apply_cursor_visibility(runtime->cursor_visible);
			runtime->push_event({.type = brc::window_event_type_e::focus, .sub_type = brc::window_event_sub_type_e::press});
			return 0;
		case WM_MOVE: {
			RECT rect{};
			GetWindowRect(hwnd, &rect);
			runtime->pos = brc::vec2i16_t(static_cast<i16>(rect.left), static_cast<i16>(rect.top));

			runtime->monitor_info = fetch_monitor_info(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY));
			runtime->push_event({.value = runtime->pos, .type = brc::window_event_type_e::repos});
			return 0;
		}
		case WM_SIZE: {
			const brc::vec2u16_t size = {LOWORD(l_param), HIWORD(l_param)};
			runtime->update_size(size, w_param == SIZE_MINIMIZED, w_param == SIZE_MAXIMIZED, runtime->has_flag(brc::window_runtime_flags_e::fullscreen));
			return 0;
		}
		case WM_INPUT: {
			const bool background = GET_RAWINPUT_CODE_WPARAM(w_param) == RIM_INPUTSINK;

			if (raw_input)
			{
				RAWINPUT   raw	= {};
				UINT	   size = sizeof(raw);
				const UINT read = GetRawInputData(reinterpret_cast<HRAWINPUT>(l_param), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER));

				if (read == static_cast<UINT>(-1))
					BRC_ERR("failed reading raw input, Windows error {0}", GetLastError());
				else if (raw.header.dwType == RIM_TYPEKEYBOARD && !background)
					handle_raw_keyboard(*runtime, raw.data.keyboard);
				else if (raw.header.dwType == RIM_TYPEMOUSE)
					handle_raw_mouse(*runtime, raw.data.mouse, background);
			}

			if (background)
				return 0;

			break;
		}
		case WM_KEYDOWN:
		case WM_KEYUP: {
			if (raw_input)
				return 0;

			const WORD scan		= LOBYTE(HIWORD(l_param));
			const bool extended = (l_param & 0x01000000) != 0;
			const bool repeat	= (l_param & (1 << 30)) != 0;
			u16		   key		= static_cast<u16>(w_param);

			if (key == VK_SHIFT)
				key = static_cast<u16>(MapVirtualKey(scan, MAPVK_VSC_TO_VK_EX));
			else if (key == VK_CONTROL)
				key = extended ? VK_RCONTROL : VK_LCONTROL;

			runtime->push_event({
				.value	  = {static_cast<i16>(scan), 0},
				.button	  = key,
				.type	  = brc::window_event_type_e::key,
				.sub_type = msg == WM_KEYUP ? brc::window_event_sub_type_e::release : (repeat ? brc::window_event_sub_type_e::repeat : brc::window_event_sub_type_e::press),
			});

			return 0;
		}
		case WM_MOUSEMOVE: {
			if (raw_input)
				return 0;

			const brc::vec2i16_t previous = runtime->mouse_position;
			runtime->mouse_position		  = {static_cast<i16>(GET_X_LPARAM(l_param)), static_cast<i16>(GET_Y_LPARAM(l_param))};
			runtime->push_event({.value = runtime->mouse_position - previous, .type = brc::window_event_type_e::delta});
			return 0;
		}
		case WM_MOUSEWHEEL: {
			if (raw_input)
				return 0;

			const f32 delta = static_cast<f32>(GET_WHEEL_DELTA_WPARAM(w_param)) / WHEEL_DELTA;
			runtime->push_event({.type = brc::window_event_type_e::wheel, .wheel_delta = delta});
			return 0;
		}
		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK:
		case WM_LBUTTONUP:
		case WM_RBUTTONDOWN:
		case WM_RBUTTONDBLCLK:
		case WM_RBUTTONUP:
		case WM_MBUTTONDOWN:
		case WM_MBUTTONDBLCLK:
		case WM_MBUTTONUP:
		case WM_XBUTTONDOWN:
		case WM_XBUTTONDBLCLK:
		case WM_XBUTTONUP: {
			const bool extra = msg == WM_XBUTTONDOWN || msg == WM_XBUTTONUP || msg == WM_XBUTTONDBLCLK;

			for (const mouse_button_t& button : MOUSE_BUTTONS)
			{
				if (msg != button.down && msg != button.double_click && msg != button.up)
					continue;

				if (extra && button.code != (GET_XBUTTON_WPARAM(w_param) == XBUTTON1 ? BRC_MOUSE_3 : BRC_MOUSE_4))
					continue;

				const bool release	  = msg == button.up;
				const bool activation = g_activation_mouse_target == hwnd && g_activation_button == button.code;

				if (activation && release)
					g_activation_mouse_target = nullptr;

				if (raw_input && (!activation || release))
					break;

				runtime->mouse_position = {static_cast<i16>(GET_X_LPARAM(l_param)), static_cast<i16>(GET_Y_LPARAM(l_param))};

				runtime->push_event({
					.value	  = runtime->mouse_position,
					.button	  = button.code,
					.type	  = brc::window_event_type_e::mouse,
					.sub_type = release ? brc::window_event_sub_type_e::release : brc::window_event_sub_type_e::press,
				});

				break;
			}

			return extra ? TRUE : 0;
		}
		default:
			break;
		}

		return DefWindowProcA(hwnd, msg, w_param, l_param);
	}

}

namespace brc
{
	void process_t::init()
	{
		SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
		SetProcessPriorityBoost(GetCurrentProcess(), FALSE);

		if (!SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS))
		{
			DWORD dwError = GetLastError();
			BRC_ERR("failed setting process priority: {0}", dwError);
		}

		const HRESULT result = CoInitialize(nullptr);
		g_com_initialized	 = SUCCEEDED(result);

		if (!g_com_initialized)
			BRC_ERR("COM initialization failed, HRESULT {0}", result);

		WNDCLASSA wc	 = {};
		wc.lpfnWndProc	 = wnd_proc;
		wc.hInstance	 = GetModuleHandle(nullptr);
		wc.lpszClassName = BRC_WINDOW_CLASS;
		wc.hCursor		 = LoadCursor(nullptr, IDC_ARROW);
		wc.style		 = CS_DBLCLKS;

		if (!RegisterClassA(&wc))
			BRC_ERR("failed registering window class, Windows error {0}", GetLastError());
	}

	void process_t::uninit()
	{
		if (!UnregisterClassA(BRC_WINDOW_CLASS, GetModuleHandle(nullptr)))
			BRC_ERR("failed unregistering window class, Windows error {0}", GetLastError());

		if (g_com_initialized)
			CoUninitialize();
	}

	void process_t::pump_os_messages()
	{
		ZoneScoped;
		MSG msg = {};

		while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}

	void process_t::get_all_monitors(vector_t<monitor_info_t>& out)
	{
		if (!EnumDisplayMonitors(nullptr, nullptr, enumerate_monitors, reinterpret_cast<LPARAM>(&out)))
			BRC_ERR("failed enumerating monitors, Windows error {0}", GetLastError());
	}

	char process_t::get_character_from_key(u32 vk)
	{
		BYTE ks[256] = {};

		if (!GetKeyboardState(ks))
			return 0;

		auto patch = [&](int vkey) {
			if (GetAsyncKeyState(vkey) & 0x8000)
				ks[vkey] |= 0x80;
			else
				ks[vkey] &= ~0x80;
		};

		patch(VK_SHIFT);
		patch(VK_CONTROL);
		patch(VK_MENU); // Alt

		const HKL  layout = GetKeyboardLayout(0);
		const UINT sc	  = MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC, layout);

		wchar_t buf[8] = {};
		int		rc	   = ToUnicodeEx(vk, sc, ks, buf, (int)std::size(buf), 0, layout);

		if (rc == -1)
		{
			// Dead key: flush state so next call isn't affected
			wchar_t dummy[8] = {};
			ToUnicodeEx(vk, sc, ks, dummy, (int)std::size(dummy), 0, layout);
			return 0;
		}

		if (rc > 0 && buf[0] <= 0x7f)
			return static_cast<char>(buf[0]);

		return 0;
	}

	bool process_t::is_key_down(input_code_e key)
	{
		const u16 code = static_cast<u16>(key);

		if (code > 0xff)
			return false;

		return (GetAsyncKeyState(code) & 0x8000) != 0;
	}

	bool process_t::is_mouse_down(input_code_e button)
	{
		return is_key_down(button);
	}

	vec2i16_t process_t::get_cursor_position()
	{
		POINT pt{};
		GetCursorPos(&pt);
		return {static_cast<i16>(pt.x), static_cast<i16>(pt.y)};
	}

	void process_t::set_cursor_position(void* window_handle, const vec2i16_t& position)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);
		POINT point = {position.x, position.y};
		ClientToScreen(hwnd, &point);
		SetCursorPos(point.x, point.y);
	}

	bool process_t::create_window(const char* title, const vec2i16_t& pos, const vec2u16_t& size, window_style_e window_style, f32 window_alpha, bool always_on_top, window_runtime_t& runtime)
	{
		const HINSTANCE instance   = GetModuleHandle(nullptr);
		const DWORD		stylew	   = get_style(window_style);
		const DWORD		ex_style   = get_ex_style(window_style, always_on_top);
		const auto		outer_size = get_outer_size_for_config(size, window_style);

		HWND hwnd = CreateWindowExA(ex_style, BRC_WINDOW_CLASS, title, stylew, pos.x, pos.y, outer_size.x, outer_size.y, nullptr, nullptr, instance, nullptr);

		if (hwnd == nullptr)
		{
			BRC_ERR("failed creating window, Windows error {0}", GetLastError());
			return false;
		}

		if (window_style == window_style_e::alpha)
			configure_alpha_window(hwnd, window_alpha);

		runtime.monitor_info	= fetch_monitor_info(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY));
		runtime.pos				= pos;
		runtime.size			= size;
		runtime.style			= window_style;
		runtime.window_handle	= hwnd;
		runtime.platform_handle = instance;
		runtime.is_hidden		= false;
		SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&runtime));

		if (FindResourceW(instance, MAKEINTRESOURCEW(executable_util_t::ICON_RESOURCE_ID), reinterpret_cast<LPCWSTR>(RT_GROUP_ICON)) != nullptr)
		{
			const UINT dpi = GetDpiForWindow(hwnd);

			struct icon_size_t
			{
				WPARAM type			 = ICON_BIG;
				i32	   width_metric	 = SM_CXICON;
				i32	   height_metric = SM_CYICON;
			};

			const icon_size_t icon_sizes[] = {
				{
					.type		   = ICON_BIG,
					.width_metric  = SM_CXICON,
					.height_metric = SM_CYICON,
				},
				{
					.type		   = ICON_SMALL,
					.width_metric  = SM_CXSMICON,
					.height_metric = SM_CYSMICON,
				},
			};

			for (const icon_size_t& icon_size : icon_sizes)
			{
				const HICON icon =
					static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(executable_util_t::ICON_RESOURCE_ID), IMAGE_ICON, GetSystemMetricsForDpi(icon_size.width_metric, dpi), GetSystemMetricsForDpi(icon_size.height_metric, dpi), LR_DEFAULTCOLOR));

				if (icon == nullptr)
				{
					BRC_ERR("failed loading window icon, Windows error {0}", GetLastError());
					continue;
				}

				SendMessageW(hwnd, WM_SETICON, icon_size.type, reinterpret_cast<LPARAM>(icon));
			}
		}

		UINT window_pos_flags = SWP_NOMOVE | SWP_NOSIZE;

		if (window_style == window_style_e::borderless)
			window_pos_flags |= SWP_FRAMECHANGED;

		SetWindowPos(hwnd, always_on_top ? HWND_TOPMOST : HWND_TOP, 0, 0, 0, 0, window_pos_flags);
		ShowWindow(hwnd, SW_SHOW);
		UpdateWindow(hwnd);

		return true;
	}

	void process_t::destroy_window(void* window_handle)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);

		if (g_raw_input_target == hwnd)
			g_raw_input_target = nullptr;

		if (g_activation_mouse_target == hwnd)
			g_activation_mouse_target = nullptr;

		const auto restore_it = std::find_if(g_fullscreen_restores.begin(), g_fullscreen_restores.end(), [&](const win32_fullscreen_restore_t& entry) { return entry.hwnd == hwnd; });

		if (restore_it != g_fullscreen_restores.end())
			g_fullscreen_restores.erase(restore_it);

		const HICON icons[] = {
			reinterpret_cast<HICON>(SendMessageW(hwnd, WM_SETICON, ICON_BIG, 0)),
			reinterpret_cast<HICON>(SendMessageW(hwnd, WM_SETICON, ICON_SMALL, 0)),
		};

		if (!DestroyWindow(hwnd))
			BRC_ERR("failed destroying window, Windows error {0}", GetLastError());

		for (HICON icon : icons)
		{
			if (icon == nullptr)
				continue;

			if (!DestroyIcon(icon))
				BRC_ERR("failed destroying window icon, Windows error {0}", GetLastError());
		}
	}

	void process_t::set_window_position(void* window_handle, const brc::vec2i16_t& pos)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		SetWindowPos(hwnd, nullptr, pos.x, pos.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
	}

	void process_t::set_window_visible(void* window_handle, bool visible)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);
		window_runtime_t* runtime = reinterpret_cast<window_runtime_t*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
		BRC_ASSERT(runtime != nullptr);
		runtime->is_hidden = !visible;
		ShowWindow(hwnd, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
	}

	void process_t::set_window_size(void* window_handle, const brc::vec2u16_t& size, window_style_e style)
	{
		HWND hwnd = static_cast<HWND>(window_handle);

		if (IsZoomed(hwnd))
			return;

		const brc::vec2u16_t outer_size = get_outer_size_for_config(size, style);
		SetWindowPos(hwnd, nullptr, 0, 0, outer_size.x, outer_size.y, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	}

	void process_t::set_window_style(void* window_handle, const vec2u16_t& size, window_style_e style)
	{
		HWND			  hwnd		 = static_cast<HWND>(window_handle);
		const DWORD		  stylew	 = get_style(style);
		const DWORD		  ex_style	 = get_ex_style(style);
		const auto		  outer_size = get_outer_size_for_config(size, style);
		window_runtime_t* runtime	 = reinterpret_cast<window_runtime_t*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
		BRC_ASSERT(runtime != nullptr);
		runtime->style = style;
		SetWindowLongPtr(hwnd, GWL_STYLE, static_cast<LONG_PTR>(stylew));
		SetWindowLongPtr(hwnd, GWL_EXSTYLE, static_cast<LONG_PTR>(ex_style));

		if (style == window_style_e::alpha)
			configure_alpha_window(hwnd, 0.5f);

		UINT window_pos_flags = SWP_NOMOVE | SWP_FRAMECHANGED | SWP_SHOWWINDOW;

		if (style != window_style_e::alpha)
			window_pos_flags |= SWP_NOZORDER;

		SetWindowPos(hwnd, style == window_style_e::alpha ? HWND_TOPMOST : nullptr, 0, 0, outer_size.x, outer_size.y, window_pos_flags);
	}

	void process_t::minimize_window(void* window_handle)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);
		ShowWindow(hwnd, SW_MINIMIZE);
	}

	void process_t::toggle_maximize_window(void* window_handle)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);
		set_window_maximized(window_handle, IsZoomed(hwnd) == FALSE);
	}

	void process_t::set_window_maximized(void* window_handle, bool maximized)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);

		window_runtime_t* const runtime = reinterpret_cast<window_runtime_t*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
		BRC_ASSERT(runtime != nullptr);

		if (runtime->has_flag(window_runtime_flags_e::fullscreen))
			return;

		const bool is_maximized = IsZoomed(hwnd) != FALSE;

		if (is_maximized != maximized)
			ShowWindow(hwnd, maximized ? SW_MAXIMIZE : SW_RESTORE);
	}

	void process_t::set_window_fullscreen(void* window_handle, bool fullscreen)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);

		window_runtime_t* const runtime = reinterpret_cast<window_runtime_t*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
		BRC_ASSERT(runtime != nullptr);

		if (runtime->has_flag(window_runtime_flags_e::fullscreen) == fullscreen)
			return;

		if (fullscreen)
		{
			MONITORINFO monitor_info = {};

			if (!get_monitor_info(hwnd, monitor_info))
				return;

			win32_fullscreen_restore_t restore = {};
			restore.hwnd					   = hwnd;
			restore.placement.length		   = sizeof(WINDOWPLACEMENT);
			restore.style					   = GetWindowLongPtr(hwnd, GWL_STYLE);
			restore.ex_style				   = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
			restore.brc_style				   = runtime->style;

			if (!GetWindowPlacement(hwnd, &restore.placement))
			{
				BRC_ERR("failed saving window placement, Windows error {0}", GetLastError());
				return;
			}

			g_fullscreen_restores.push_back(restore);

			runtime->set_flag(window_runtime_flags_e::fullscreen, true);
			runtime->style = window_style_e::borderless;

			const RECT& monitor_rect = monitor_info.rcMonitor;
			SetWindowLongPtr(hwnd, GWL_STYLE, static_cast<LONG_PTR>(WS_POPUP | WS_VISIBLE));
			SetWindowPos(hwnd, HWND_TOP, monitor_rect.left, monitor_rect.top, monitor_rect.right - monitor_rect.left, monitor_rect.bottom - monitor_rect.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
		}
		else
		{
			const auto restore_it = std::find_if(g_fullscreen_restores.begin(), g_fullscreen_restores.end(), [&](const win32_fullscreen_restore_t& entry) { return entry.hwnd == hwnd; });

			BRC_ASSERT(restore_it != g_fullscreen_restores.end());
			runtime->remove_flag(window_runtime_flags_e::fullscreen);

			const win32_fullscreen_restore_t restore = *restore_it;
			g_fullscreen_restores.erase(restore_it);

			runtime->style = restore.brc_style;
			SetWindowLongPtr(hwnd, GWL_STYLE, restore.style);
			SetWindowLongPtr(hwnd, GWL_EXSTYLE, restore.ex_style);
			SetWindowPlacement(hwnd, &restore.placement);
			SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
		}
	}

	void process_t::bring_to_front(void* window_handle)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);

		if (IsIconic(hwnd))
			ShowWindow(hwnd, SW_RESTORE);

		SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
		SetForegroundWindow(hwnd);
	}

	void process_t::set_cursor_confinement(void* window_handle, window_cursor_confinement_e conf)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);

		window_runtime_t* const runtime = reinterpret_cast<window_runtime_t*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
		BRC_ASSERT(runtime != nullptr);

		if (runtime->update_cursor_confinement(conf, runtime->cursor_confinement_position))
			apply_cursor_confinement(hwnd, conf, runtime->cursor_confinement_position);
	}

	void process_t::set_cursor_confinement_position(void* window_handle, const vec2i16_t& position)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);

		window_runtime_t* const runtime = reinterpret_cast<window_runtime_t*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
		BRC_ASSERT(runtime != nullptr);

		if (runtime->update_cursor_confinement(window_cursor_confinement_e::position, position))
			apply_cursor_confinement(hwnd, runtime->cursor_confinement, position);
	}

	void process_t::set_cursor_state(window_cursor_state_e state)
	{
		g_cursor_state = state;
		apply_cursor_state();
	}

	void process_t::set_cursor_visible(void* window_handle, bool visible)
	{
		HWND hwnd = static_cast<HWND>(window_handle);
		BRC_ASSERT(hwnd != nullptr);

		window_runtime_t* const runtime = reinterpret_cast<window_runtime_t*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
		BRC_ASSERT(runtime != nullptr);

		if (runtime->cursor_visible == visible)
			return;

		runtime->cursor_visible = visible;

		if (runtime->has_flag(window_runtime_flags_e::has_focus))
			apply_cursor_visibility(visible);
	}

}
