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

#include "core/common/size_definitions.hpp"

#ifdef BRC_PLATFORM_WINDOWS

#define BRC_MOUSE_0		 0x01u // VK_LBUTTON
#define BRC_MOUSE_1		 0x02u // VK_RBUTTON
#define BRC_MOUSE_2		 0x04u // VK_MBUTTON
#define BRC_MOUSE_3		 0x05u // VK_XBUTTON1
#define BRC_MOUSE_4		 0x06u // VK_XBUTTON2
#define BRC_MOUSE_5		 0x0105u
#define BRC_MOUSE_6		 0x0106u
#define BRC_MOUSE_7		 0x0107u
#define BRC_MOUSE_LAST	 BRC_MOUSE_7
#define BRC_MOUSE_LEFT	 BRC_MOUSE_0
#define BRC_MOUSE_RIGHT	 BRC_MOUSE_1
#define BRC_MOUSE_MIDDLE BRC_MOUSE_2

#define BRC_GAMEPAD_A			  0x5800u // VK_PAD_A
#define BRC_GAMEPAD_B			  0x5801u // VK_PAD_B
#define BRC_GAMEPAD_X			  0x5802u // VK_PAD_X
#define BRC_GAMEPAD_Y			  0x5803u // VK_PAD_Y
#define BRC_GAMEPAD_RIGHT_BUMPER  0x5804u // VK_PAD_RSHOULDER
#define BRC_GAMEPAD_LEFT_BUMPER	  0x5805u // VK_PAD_LSHOULDER
#define BRC_GAMEPAD_DPAD_UP		  0x5810u // VK_PAD_DPAD_UP
#define BRC_GAMEPAD_DPAD_DOWN	  0x5811u // VK_PAD_DPAD_DOWN
#define BRC_GAMEPAD_DPAD_LEFT	  0x5812u // VK_PAD_DPAD_LEFT
#define BRC_GAMEPAD_DPAD_RIGHT	  0x5813u // VK_PAD_DPAD_RIGHT
#define BRC_GAMEPAD_START		  0x5814u // VK_PAD_START
#define BRC_GAMEPAD_BACK		  0x5815u // VK_PAD_BACK
#define BRC_GAMEPAD_LEFT_THUMB	  0x5816u // VK_PAD_LTHUMB_PRESS
#define BRC_GAMEPAD_RIGHT_THUMB	  0x5817u // VK_PAD_RTHUMB_PRESS
#define BRC_GAMEPAD_GUIDE		  0x5818u
#define BRC_GAMEPAD_LEFT_TRIGGER  4u
#define BRC_GAMEPAD_RIGHT_TRIGGER 5u
#define BRC_GAMEPAD_LAST		  BRC_GAMEPAD_RIGHT_TRIGGER

#define BRC_KEY_UNKNOWN (0xFFFEu)
#define BRC_KEY_A		0x41u
#define BRC_KEY_B		0x42u
#define BRC_KEY_C		0x43u
#define BRC_KEY_D		0x44u
#define BRC_KEY_E		0x45u
#define BRC_KEY_F		0x46u
#define BRC_KEY_G		0x47u
#define BRC_KEY_H		0x48u
#define BRC_KEY_I		0x49u
#define BRC_KEY_J		0x4Au
#define BRC_KEY_K		0x4Bu
#define BRC_KEY_L		0x4Cu
#define BRC_KEY_M		0x4Du
#define BRC_KEY_N		0x4Eu
#define BRC_KEY_O		0x4Fu
#define BRC_KEY_P		0x50u
#define BRC_KEY_Q		0x51u
#define BRC_KEY_R		0x52u
#define BRC_KEY_S		0x53u
#define BRC_KEY_T		0x54u
#define BRC_KEY_U		0x55u
#define BRC_KEY_V		0x56u
#define BRC_KEY_W		0x57u
#define BRC_KEY_X		0x58u
#define BRC_KEY_Y		0x59u
#define BRC_KEY_Z		0x5Au

#define BRC_KEY_0 0x30u
#define BRC_KEY_1 0x31u
#define BRC_KEY_2 0x32u
#define BRC_KEY_3 0x33u
#define BRC_KEY_4 0x34u
#define BRC_KEY_5 0x35u
#define BRC_KEY_6 0x36u
#define BRC_KEY_7 0x37u
#define BRC_KEY_8 0x38u
#define BRC_KEY_9 0x39u

#define BRC_KEY_RETURN	  0x0Du // VK_RETURN
#define BRC_KEY_ESCAPE	  0x1Bu // VK_ESCAPE
#define BRC_KEY_BACKSPACE 0x08u // VK_BACK
#define BRC_KEY_TAB		  0x09u // VK_TAB
#define BRC_KEY_SPACE	  0x20u // VK_SPACE

#define BRC_KEY_MINUS		  0xBDu // VK_OEM_MINUS
#define BRC_KEY_TILDE		  0xC0u // VK_OEM_3
#define BRC_KEY_ANGLE_BRACKET 0xE2u // VK_OEM_102
#define BRC_KEY_COMMA		  0xBCu // VK_OEM_COMMA
#define BRC_KEY_PERIOD		  0xBEu // VK_OEM_PERIOD
#define BRC_KEY_SLASH		  0xBFu // VK_OEM_2
#define BRC_KEY_CAPSLOCK	  0x14u // VK_CAPITAL

#define BRC_KEY_F1	0x70u // VK_F1
#define BRC_KEY_F2	0x71u // VK_F2
#define BRC_KEY_F3	0x72u // VK_F3
#define BRC_KEY_F4	0x73u // VK_F4
#define BRC_KEY_F5	0x74u // VK_F5
#define BRC_KEY_F6	0x75u // VK_F6
#define BRC_KEY_F7	0x76u // VK_F7
#define BRC_KEY_F8	0x77u // VK_F8
#define BRC_KEY_F9	0x78u // VK_F9
#define BRC_KEY_F10 0x79u // VK_F10
#define BRC_KEY_F11 0x7Au // VK_F11
#define BRC_KEY_F12 0x7Bu // VK_F12
#define BRC_KEY_F13 0x7Cu // VK_F13
#define BRC_KEY_F14 0x7Du // VK_F14
#define BRC_KEY_F15 0x7Eu // VK_F15

#define BRC_KEY_PRINTSCREEN	 0x2Au // VK_PRINT
#define BRC_KEY_SCROLLLOCK	 0x91u // VK_SCROLL
#define BRC_KEY_PAUSE		 0x13u // VK_PAUSE
#define BRC_KEY_INSERT		 0x2Du // VK_INSERT
#define BRC_KEY_HOME		 0x24u // VK_HOME
#define BRC_KEY_PAGEUP		 0x21u // VK_PRIOR
#define BRC_KEY_DELETE		 0x2Eu // VK_DELETE
#define BRC_KEY_END			 0x23u // VK_END
#define BRC_KEY_PAGEDOWN	 0x22u // VK_NEXT
#define BRC_KEY_RIGHT		 0x27u // VK_RIGHT
#define BRC_KEY_LEFT		 0x25u // VK_LEFT
#define BRC_KEY_DOWN		 0x28u // VK_DOWN
#define BRC_KEY_UP			 0x26u // VK_UP
#define BRC_KEY_NUMLOCKCLEAR 0x0Cu // VK_CLEAR

#define BRC_KEY_KP_DECIMAL	0x6Eu // VK_DECIMAL
#define BRC_KEY_KP_DIVIDE	0x6Fu // VK_DIVIDE
#define BRC_KEY_KP_MULTIPLY 0x6Au // VK_MULTIPLY
#define BRC_KEY_KP_MINUS	0xBDu // VK_OEM_MINUS
#define BRC_KEY_KP_PLUS		0xBBu // VK_OEM_PLUS
#define BRC_KEY_KP_ENTER	0x0Du // VK_RETURN
#define BRC_KEY_KP_1		0x61u // VK_NUMPAD1
#define BRC_KEY_KP_2		0x62u // VK_NUMPAD2
#define BRC_KEY_KP_3		0x63u // VK_NUMPAD3
#define BRC_KEY_KP_4		0x64u // VK_NUMPAD4
#define BRC_KEY_KP_5		0x65u // VK_NUMPAD5
#define BRC_KEY_KP_6		0x66u // VK_NUMPAD6
#define BRC_KEY_KP_7		0x67u // VK_NUMPAD7
#define BRC_KEY_KP_8		0x68u // VK_NUMPAD8
#define BRC_KEY_KP_9		0x69u // VK_NUMPAD9
#define BRC_KEY_KP_0		0x60u // VK_NUMPAD0

#define BRC_KEY_LCTRL  0xA2u // VK_LCONTROL
#define BRC_KEY_LSHIFT 0xA0u // VK_LSHIFT
#define BRC_KEY_LALT   0xA4u // VK_LMENU
#define BRC_KEY_LGUI   0x5Bu // VK_LWIN
#define BRC_KEY_RCTRL  0xA3u // VK_RCONTROL
#define BRC_KEY_RSHIFT 0xA1u // VK_RSHIFT
#define BRC_KEY_RALT   0xA5u // VK_RMENU
#define BRC_KEY_RGUI   0x5Cu // VK_RWIN

#endif

#ifdef BRC_PLATFORM_OSX

#define BRC_MOUSE_0		 0x1000u
#define BRC_MOUSE_1		 0x1001u
#define BRC_MOUSE_2		 0x1002u
#define BRC_MOUSE_3		 0x1003u
#define BRC_MOUSE_4		 0x1004u
#define BRC_MOUSE_5		 0x1005u
#define BRC_MOUSE_6		 0x1006u
#define BRC_MOUSE_7		 0x1007u
#define BRC_MOUSE_LAST	 BRC_MOUSE_7
#define BRC_MOUSE_LEFT	 BRC_MOUSE_0
#define BRC_MOUSE_RIGHT	 BRC_MOUSE_1
#define BRC_MOUSE_MIDDLE BRC_MOUSE_2

#define BRC_GAMEPAD_A			  0x2000u
#define BRC_GAMEPAD_B			  0x2001u
#define BRC_GAMEPAD_X			  0x2002u
#define BRC_GAMEPAD_Y			  0x2003u
#define BRC_GAMEPAD_LEFT_BUMPER	  0x2004u
#define BRC_GAMEPAD_RIGHT_BUMPER  0x2005u
#define BRC_GAMEPAD_BACK		  0x2006u
#define BRC_GAMEPAD_START		  0x2007u
#define BRC_GAMEPAD_GUIDE		  0x2008u
#define BRC_GAMEPAD_LEFT_THUMB	  0x2009u
#define BRC_GAMEPAD_RIGHT_THUMB	  0x200Au
#define BRC_GAMEPAD_DPAD_UP		  0x200Bu
#define BRC_GAMEPAD_DPAD_RIGHT	  0x200Cu
#define BRC_GAMEPAD_DPAD_DOWN	  0x200Du
#define BRC_GAMEPAD_DPAD_LEFT	  0x200Eu
#define BRC_GAMEPAD_LEFT_TRIGGER  0x200Fu
#define BRC_GAMEPAD_RIGHT_TRIGGER 0x2010u
#define BRC_GAMEPAD_LAST		  BRC_GAMEPAD_RIGHT_TRIGGER

#define BRC_KEY_UNKNOWN (0xFFFEu)
#define BRC_KEY_A		0x00
#define BRC_KEY_B		0x0B
#define BRC_KEY_C		0x08
#define BRC_KEY_D		0x02
#define BRC_KEY_E		0x0E
#define BRC_KEY_F		0x03
#define BRC_KEY_G		0x05
#define BRC_KEY_H		0x04
#define BRC_KEY_I		0x22
#define BRC_KEY_J		0x26
#define BRC_KEY_K		0x28
#define BRC_KEY_L		0x25
#define BRC_KEY_M		0x2E
#define BRC_KEY_N		0x2D
#define BRC_KEY_O		0x1F
#define BRC_KEY_P		0x23
#define BRC_KEY_Q		0x0C
#define BRC_KEY_R		0x0F
#define BRC_KEY_S		0x01
#define BRC_KEY_T		0x11
#define BRC_KEY_U		0x20
#define BRC_KEY_V		0x09
#define BRC_KEY_W		0x0D
#define BRC_KEY_X		0x07
#define BRC_KEY_Y		0x10
#define BRC_KEY_Z		0x06

#define BRC_KEY_0 0x1D
#define BRC_KEY_1 0x12
#define BRC_KEY_2 0x13
#define BRC_KEY_3 0x14
#define BRC_KEY_4 0x15
#define BRC_KEY_5 0x17
#define BRC_KEY_6 0x16
#define BRC_KEY_7 0x1A
#define BRC_KEY_8 0x1C
#define BRC_KEY_9 0x19

#define BRC_KEY_RETURN	  0x24
#define BRC_KEY_ESCAPE	  0x35
#define BRC_KEY_BACKSPACE 0x33
#define BRC_KEY_TAB		  0x30
#define BRC_KEY_SPACE	  0x31

#define BRC_KEY_MINUS		  0x1B // '-'
#define BRC_KEY_TILDE		  0x32 // '`'
#define BRC_KEY_ANGLE_BRACKET 0x0A // kVK_ISO_Section
#define BRC_KEY_COMMA		  0x2B	// ','
#define BRC_KEY_PERIOD		  0x2F	// '.'
#define BRC_KEY_SLASH		  0x2C	// '/'
#define BRC_KEY_CAPSLOCK	  0x39

#define BRC_KEY_F1	0x7A
#define BRC_KEY_F2	0x78
#define BRC_KEY_F3	0x63
#define BRC_KEY_F4	0x76
#define BRC_KEY_F5	0x60
#define BRC_KEY_F6	0x61
#define BRC_KEY_F7	0x62
#define BRC_KEY_F8	0x64
#define BRC_KEY_F9	0x65
#define BRC_KEY_F10 0x6D
#define BRC_KEY_F11 0x67
#define BRC_KEY_F12 0x6F
#define BRC_KEY_F13 0x69
#define BRC_KEY_F14 0x6B
#define BRC_KEY_F15 0x71

#define BRC_KEY_PRINTSCREEN 0xFF01u
#define BRC_KEY_SCROLLLOCK	0xFF02u
#define BRC_KEY_PAUSE		0xFF03u

#define BRC_KEY_INSERT		 0x72 // "Help" key on some older Mac keyboards
#define BRC_KEY_HOME		 0x73
#define BRC_KEY_PAGEUP		 0x74
#define BRC_KEY_DELETE		 0x75
#define BRC_KEY_END			 0x77
#define BRC_KEY_PAGEDOWN	 0x79
#define BRC_KEY_RIGHT		 0x7C
#define BRC_KEY_LEFT		 0x7B
#define BRC_KEY_DOWN		 0x7D
#define BRC_KEY_UP			 0x7E
#define BRC_KEY_NUMLOCKCLEAR 0xFF04u

#define BRC_KEY_KP_DECIMAL	0x41
#define BRC_KEY_KP_DIVIDE	0x4B
#define BRC_KEY_KP_MULTIPLY 0x43
#define BRC_KEY_KP_MINUS	0x4E
#define BRC_KEY_KP_PLUS		0x45
#define BRC_KEY_KP_ENTER	0x4C
#define BRC_KEY_KP_1		0x53
#define BRC_KEY_KP_2		0x54
#define BRC_KEY_KP_3		0x55
#define BRC_KEY_KP_4		0x56
#define BRC_KEY_KP_5		0x57
#define BRC_KEY_KP_6		0x58
#define BRC_KEY_KP_7		0x59
#define BRC_KEY_KP_8		0x5B
#define BRC_KEY_KP_9		0x5C
#define BRC_KEY_KP_0		0x52

#define BRC_KEY_LCTRL  0x3B
#define BRC_KEY_LSHIFT 0x38
#define BRC_KEY_LALT   0x3A // Option key
#define BRC_KEY_LGUI   0x37 // Command key
#define BRC_KEY_RCTRL  0x3E
#define BRC_KEY_RSHIFT 0x3C
#define BRC_KEY_RALT   0x3D // Option key
#define BRC_KEY_RGUI   0x36 // Command key

#endif

namespace brc
{
	/// <summary>
	/// Platform-mapped keyboard key, mouse button, and gamepad button identifiers delivered to input callbacks and polling helpers.
	/// Underlying numeric values are platform-specific (Win32 virtual-key / XInput codes on Windows); always compare using enum names rather than raw integer values.
	/// </summary>
	enum class input_code_e : u16
	{
		key_unknown		  = BRC_KEY_UNKNOWN,
		key_a			  = BRC_KEY_A,
		key_b			  = BRC_KEY_B,
		key_c			  = BRC_KEY_C,
		key_d			  = BRC_KEY_D,
		key_e			  = BRC_KEY_E,
		key_f			  = BRC_KEY_F,
		key_g			  = BRC_KEY_G,
		key_h			  = BRC_KEY_H,
		key_i			  = BRC_KEY_I,
		key_j			  = BRC_KEY_J,
		key_k			  = BRC_KEY_K,
		key_l			  = BRC_KEY_L,
		key_m			  = BRC_KEY_M,
		key_n			  = BRC_KEY_N,
		key_o			  = BRC_KEY_O,
		key_p			  = BRC_KEY_P,
		key_q			  = BRC_KEY_Q,
		key_r			  = BRC_KEY_R,
		key_s			  = BRC_KEY_S,
		key_t			  = BRC_KEY_T,
		key_u			  = BRC_KEY_U,
		key_v			  = BRC_KEY_V,
		key_w			  = BRC_KEY_W,
		key_x			  = BRC_KEY_X,
		key_y			  = BRC_KEY_Y,
		key_z			  = BRC_KEY_Z,
		key_alpha0		  = BRC_KEY_0,
		key_alpha1		  = BRC_KEY_1,
		key_alpha2		  = BRC_KEY_2,
		key_alpha3		  = BRC_KEY_3,
		key_alpha4		  = BRC_KEY_4,
		key_alpha5		  = BRC_KEY_5,
		key_alpha6		  = BRC_KEY_6,
		key_alpha7		  = BRC_KEY_7,
		key_alpha8		  = BRC_KEY_8,
		key_alpha9		  = BRC_KEY_9,
		key_return		  = BRC_KEY_RETURN,
		key_escape		  = BRC_KEY_ESCAPE,
		key_backspace	  = BRC_KEY_BACKSPACE,
		key_tab			  = BRC_KEY_TAB,
		key_space		  = BRC_KEY_SPACE,
		key_minus		  = BRC_KEY_MINUS,
		key_tilde		  = BRC_KEY_TILDE,
		key_angle_bracket = BRC_KEY_ANGLE_BRACKET,
		key_comma		  = BRC_KEY_COMMA,
		key_period		  = BRC_KEY_PERIOD,
		key_slash		  = BRC_KEY_SLASH,
		key_capslock	  = BRC_KEY_CAPSLOCK,
		key_f1			  = BRC_KEY_F1,
		key_f2			  = BRC_KEY_F2,
		key_f3			  = BRC_KEY_F3,
		key_f4			  = BRC_KEY_F4,
		key_f5			  = BRC_KEY_F5,
		key_f6			  = BRC_KEY_F6,
		key_f7			  = BRC_KEY_F7,
		key_f8			  = BRC_KEY_F8,
		key_f9			  = BRC_KEY_F9,
		key_f10			  = BRC_KEY_F10,
		key_f11			  = BRC_KEY_F11,
		key_f12			  = BRC_KEY_F12,
		key_printscreen	  = BRC_KEY_PRINTSCREEN,
		key_scrolllock	  = BRC_KEY_SCROLLLOCK,
		key_pause		  = BRC_KEY_PAUSE,
		key_insert		  = BRC_KEY_INSERT,
		key_home		  = BRC_KEY_HOME,
		key_pageup		  = BRC_KEY_PAGEUP,
		key_delete		  = BRC_KEY_DELETE,
		key_end			  = BRC_KEY_END,
		key_pagedown	  = BRC_KEY_PAGEDOWN,
		key_right		  = BRC_KEY_RIGHT,
		key_left		  = BRC_KEY_LEFT,
		key_down		  = BRC_KEY_DOWN,
		key_up			  = BRC_KEY_UP,
		key_numlock_clear = BRC_KEY_NUMLOCKCLEAR,
		keypad_decimal	  = BRC_KEY_KP_DECIMAL,
		keypad_divide	  = BRC_KEY_KP_DIVIDE,
		keypad_multiply	  = BRC_KEY_KP_MULTIPLY,
		keypad_minus	  = BRC_KEY_KP_MINUS,
		keypad_plus		  = BRC_KEY_KP_PLUS,
		keypad_enter	  = BRC_KEY_KP_ENTER,
		keypad_1		  = BRC_KEY_KP_1,
		keypad_2		  = BRC_KEY_KP_2,
		keypad_3		  = BRC_KEY_KP_3,
		keypad_4		  = BRC_KEY_KP_4,
		keypad_5		  = BRC_KEY_KP_5,
		keypad_6		  = BRC_KEY_KP_6,
		keypad_7		  = BRC_KEY_KP_7,
		keypad_8		  = BRC_KEY_KP_8,
		keypad_9		  = BRC_KEY_KP_9,
		keypad_0		  = BRC_KEY_KP_0,
		key_f13			  = BRC_KEY_F13,
		key_f14			  = BRC_KEY_F14,
		key_f15			  = BRC_KEY_F15,
		key_lctrl		  = BRC_KEY_LCTRL,
		key_lshift		  = BRC_KEY_LSHIFT,
		key_lalt		  = BRC_KEY_LALT,
		key_lgui		  = BRC_KEY_LGUI,
		key_rctrl		  = BRC_KEY_RCTRL,
		key_rshift		  = BRC_KEY_RSHIFT,
		key_ralt		  = BRC_KEY_RALT,
		key_rgui		  = BRC_KEY_RGUI,

		mouse_unknown = BRC_KEY_UNKNOWN,
		mouse_0		  = BRC_MOUSE_0,
		mouse_1		  = BRC_MOUSE_1,
		mouse_2		  = BRC_MOUSE_2,
		mouse_3		  = BRC_MOUSE_3,
		mouse_4		  = BRC_MOUSE_4,
		mouse_5		  = BRC_MOUSE_5,
		mouse_6		  = BRC_MOUSE_6,
		mouse_7		  = BRC_MOUSE_7,
		mouse_last	  = BRC_MOUSE_LAST,
		mouse_left	  = BRC_MOUSE_LEFT,
		mouse_right	  = BRC_MOUSE_RIGHT,
		mouse_middle  = BRC_MOUSE_MIDDLE,

		joystick_unknown = BRC_KEY_UNKNOWN,

		gamepad_unknown	   = BRC_KEY_UNKNOWN,
		gamepad_a		   = BRC_GAMEPAD_A,
		gamepad_b		   = BRC_GAMEPAD_B,
		gamepad_x		   = BRC_GAMEPAD_X,
		gamepad_y		   = BRC_GAMEPAD_Y,
		gamepad_l_bumper   = BRC_GAMEPAD_LEFT_BUMPER,
		gamepad_r_bumper   = BRC_GAMEPAD_RIGHT_BUMPER,
		gamepad_back	   = BRC_GAMEPAD_BACK,
		gamepad_start	   = BRC_GAMEPAD_START,
		gamepad_guide	   = BRC_GAMEPAD_GUIDE,
		gamepad_l_thumb	   = BRC_GAMEPAD_LEFT_THUMB,
		gamepad_r_thumb	   = BRC_GAMEPAD_RIGHT_THUMB,
		gamepad_dpad_up	   = BRC_GAMEPAD_DPAD_UP,
		gamepad_dpad_right = BRC_GAMEPAD_DPAD_RIGHT,
		gamepad_dpad_down  = BRC_GAMEPAD_DPAD_DOWN,
		gamepad_dpad_left  = BRC_GAMEPAD_DPAD_LEFT,
		gamepad_dpad_last  = BRC_GAMEPAD_LAST,
		gamepad_l_trigger  = BRC_GAMEPAD_LEFT_TRIGGER,
		gamepad_r_trigger  = BRC_GAMEPAD_RIGHT_TRIGGER,
		gamepad_last	   = BRC_GAMEPAD_LAST,
	};

} // namespace brc
