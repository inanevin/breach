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
#include "core/platform/common_window.hpp"
#include "core/input/input_mappings.hpp"
#include "core/io/assert.hpp"
#include "core/io/file_system.hpp"
#include "core/io/log.hpp"
#include "core/common/hashing.hpp"
#include "core/math/vec2i16.hpp"
#include "core/math/vec2u16.hpp"
#include "core/data/string_util.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <spawn.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <unistd.h>

#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/CAMetalLayer.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

extern char** environ;

@class BrcWindow;
@class BrcMetalView;
@class BrcWindowDelegate;

namespace
{
	struct osx_cursor_state_t
	{
		bool							 cursor_hidden	 = false;
		bool							 mouse_disassoc	 = false;
		brc::window_cursor_state_e		 current_cursor	 = brc::window_cursor_state_e::arrow;
		brc::window_cursor_confinement_e confinement	 = brc::window_cursor_confinement_e::none;
		brc::vec2i16_t					 lock_pos		 = brc::vec2i16_t::zero;
		NSWindow*						 confined_window = nil;
	};

	osx_cursor_state_t	 g_cursor_state		 = {};
	bool				 g_key_down_map[256] = {};
	bool				 g_mouse_down_map[8] = {};
	NSEventModifierFlags g_last_modifiers	 = 0;

	CGFloat get_primary_screen_height_pt()
	{
		NSArray<NSScreen*>* screens = [NSScreen screens];

		if (screens == nil || [screens count] == 0)
			return 0.0;

		return screens[0].frame.size.height;
	}

	CGFloat get_primary_screen_scale()
	{
		NSArray<NSScreen*>* screens = [NSScreen screens];

		if (screens == nil || [screens count] == 0)
			return 1.0;

		const CGFloat scale = screens[0].backingScaleFactor;
		return scale > 0.0 ? scale : 1.0;
	}

	CGFloat get_window_scale(NSWindow* window)
	{
		if (window != nil)
		{
			const CGFloat scale = [window backingScaleFactor];

			if (scale > 0.0)
				return scale;
		}

		return get_primary_screen_scale();
	}

	brc::vec2i16_t screen_pt_to_top_left_px(NSPoint pt)
	{
		const CGFloat primary_h = get_primary_screen_height_pt();
		const CGFloat scale		= get_primary_screen_scale();
		const CGFloat px_x		= std::round(pt.x * scale);
		const CGFloat px_y		= std::round((primary_h - pt.y) * scale);
		return {static_cast<i16>(px_x), static_cast<i16>(px_y)};
	}

	NSPoint top_left_px_to_screen_pt(brc::vec2i16_t px)
	{
		const CGFloat primary_h = get_primary_screen_height_pt();
		const CGFloat scale		= get_primary_screen_scale();
		return NSMakePoint(static_cast<CGFloat>(px.x) / scale, primary_h - static_cast<CGFloat>(px.y) / scale);
	}

	CGPoint top_left_px_to_cg_pt(brc::vec2i16_t px)
	{
		const CGFloat scale = get_primary_screen_scale();
		return CGPointMake(static_cast<CGFloat>(px.x) / scale, static_cast<CGFloat>(px.y) / scale);
	}

	brc::monitor_info_t fetch_monitor_info(NSScreen* screen)
	{
		brc::monitor_info_t info = {};

		if (screen == nil)
			return info;

		NSArray<NSScreen*>* screens	  = [NSScreen screens];
		const CGFloat		primary_h = get_primary_screen_height_pt();
		const CGFloat		primary_s = get_primary_screen_scale();
		const CGFloat		scale	  = screen.backingScaleFactor > 0.0 ? screen.backingScaleFactor : 1.0;
		const NSRect		frame	  = screen.frame;
		const NSRect		visible	  = screen.visibleFrame;

		const CGFloat work_top_pt = primary_h - (visible.origin.y + visible.size.height);
		info.position			  = {static_cast<i16>(std::round(visible.origin.x * primary_s)), static_cast<i16>(std::round(work_top_pt * primary_s))};
		info.size				  = {static_cast<u16>(std::round(frame.size.width * scale)), static_cast<u16>(std::round(frame.size.height * scale))};
		info.work_size			  = {static_cast<u16>(std::round(visible.size.width * scale)), static_cast<u16>(std::round(visible.size.height * scale))};
		info.dpi_scale			  = static_cast<f32>(scale);
		info.dpi				  = static_cast<u32>(std::round(96.0 * scale));
		info.is_primary			  = screens != nil && [screens count] > 0 && screen == screens[0];

		NSNumber* screen_number = screen.deviceDescription[@"NSScreenNumber"];
		const u32 display_id	= screen_number != nil ? [screen_number unsignedIntValue] : 0u;
		info.device_hash		= brc::hashing_t::hash_u64(&display_id, sizeof(display_id));
		return info;
	}

	void push_event(brc::window_runtime_t& runtime, const brc::window_event_t& ev)
	{
		if (runtime.event_callback != nullptr)
			runtime.event_callback(runtime.window_handle, ev, runtime.event_callback_user_data);
	}

	void apply_cursor_visibility(bool visible)
	{
		if (visible && g_cursor_state.cursor_hidden)
		{
			[NSCursor unhide];
			g_cursor_state.cursor_hidden = false;
		}
		else if (!visible && !g_cursor_state.cursor_hidden)
		{
			[NSCursor hide];
			g_cursor_state.cursor_hidden = true;
		}
	}

	void apply_cursor_shape(brc::window_cursor_state_e state)
	{
		g_cursor_state.current_cursor = state;

		switch (state)
		{
		case brc::window_cursor_state_e::arrow:
			[[NSCursor arrowCursor] set];
			break;
		case brc::window_cursor_state_e::hand:
			[[NSCursor pointingHandCursor] set];
			break;
		case brc::window_cursor_state_e::resize_hr:
			[[NSCursor resizeLeftRightCursor] set];
			break;
		case brc::window_cursor_state_e::resize_vt:
			[[NSCursor resizeUpDownCursor] set];
			break;
		case brc::window_cursor_state_e::resize_nwse:
			if (@available(macOS 15.0, *))
				[[NSCursor frameResizeCursorFromPosition:NSCursorFrameResizePositionTopLeft inDirections:NSCursorFrameResizeDirectionsAll] set];
			else
				[[NSCursor crosshairCursor] set];
			break;
		case brc::window_cursor_state_e::resize_nesw:
			if (@available(macOS 15.0, *))
				[[NSCursor frameResizeCursorFromPosition:NSCursorFrameResizePositionTopRight inDirections:NSCursorFrameResizeDirectionsAll] set];
			else
				[[NSCursor crosshairCursor] set];
			break;
		case brc::window_cursor_state_e::caret:
			[[NSCursor IBeamCursor] set];
			break;
		default:
			[[NSCursor arrowCursor] set];
			break;
		}
	}

	void release_cursor_confinement()
	{
		if (g_cursor_state.mouse_disassoc)
		{
			CGAssociateMouseAndMouseCursorPosition(true);
			g_cursor_state.mouse_disassoc = false;
		}

		g_cursor_state.confinement	   = brc::window_cursor_confinement_e::none;
		g_cursor_state.confined_window = nil;
	}

	void apply_cursor_confinement(NSWindow* window, brc::window_cursor_confinement_e conf, brc::vec2i16_t pos)
	{
		if (conf == brc::window_cursor_confinement_e::none || window == nil)
		{
			release_cursor_confinement();
			return;
		}

		g_cursor_state.confinement	   = conf;
		g_cursor_state.lock_pos		   = pos;
		g_cursor_state.confined_window = window;

		if (conf == brc::window_cursor_confinement_e::window)
		{
			if (g_cursor_state.mouse_disassoc)
			{
				CGAssociateMouseAndMouseCursorPosition(true);
				g_cursor_state.mouse_disassoc = false;
			}

			return;
		}

		const NSRect  content_rect = [window contentRectForFrameRect:[window frame]];
		const CGFloat primary_h	   = get_primary_screen_height_pt();
		const CGFloat win_scale	   = get_window_scale(window);
		CGPoint		  warp_pt	   = CGPointZero;

		if (conf == brc::window_cursor_confinement_e::center)
		{
			const CGFloat cx = content_rect.origin.x + content_rect.size.width * 0.5;
			const CGFloat cy = primary_h - (content_rect.origin.y + content_rect.size.height * 0.5);
			warp_pt			 = CGPointMake(cx, cy);
		}
		else if (conf == brc::window_cursor_confinement_e::position)
		{
			const CGFloat top_y = primary_h - (content_rect.origin.y + content_rect.size.height);
			warp_pt				= CGPointMake(content_rect.origin.x + static_cast<CGFloat>(pos.x) / win_scale, top_y + static_cast<CGFloat>(pos.y) / win_scale);
		}
		else
		{
			const NSPoint mouse_loc = [NSEvent mouseLocation];
			warp_pt					= CGPointMake(mouse_loc.x, primary_h - mouse_loc.y);
		}

		CGWarpMouseCursorPosition(warp_pt);
		CGAssociateMouseAndMouseCursorPosition(false);
		g_cursor_state.mouse_disassoc = true;
	}

	u16 mouse_button_to_code(NSInteger button_number)
	{
		switch (button_number)
		{
		case 0:
			return BRC_MOUSE_0;
		case 1:
			return BRC_MOUSE_1;
		case 2:
			return BRC_MOUSE_2;
		case 3:
			return BRC_MOUSE_3;
		case 4:
			return BRC_MOUSE_4;
		case 5:
			return BRC_MOUSE_5;
		case 6:
			return BRC_MOUSE_6;
		case 7:
			return BRC_MOUSE_7;
		default:
			return BRC_KEY_UNKNOWN;
		}
	}

	enum class border_hit_e : u8
	{
		none = 0,
		left,
		right,
		top,
		bottom,
		top_left,
		top_right,
		bottom_left,
		bottom_right,
	};

	border_hit_e hit_test_border(const brc::window_runtime_t& runtime, brc::vec2i16_t client_px)
	{
		if (runtime.style != brc::window_style_e::borderless || runtime.has_flag(brc::window_runtime_flags_e::maximized) || runtime.has_flag(brc::window_runtime_flags_e::fullscreen))
			return border_hit_e::none;

		const i32 border = std::max<i32>(static_cast<i32>(runtime.resize_border_width), static_cast<i32>(std::round(6.0f * runtime.monitor_info.dpi_scale)));
		const i32 w		 = static_cast<i32>(runtime.size.x);
		const i32 h		 = static_cast<i32>(runtime.size.y);
		const i32 x		 = static_cast<i32>(client_px.x);
		const i32 y		 = static_cast<i32>(client_px.y);

		const bool on_left	 = x >= 0 && x < border;
		const bool on_right	 = x >= w - border && x <= w;
		const bool on_top	 = y >= 0 && y < border;
		const bool on_bottom = y >= h - border && y <= h;

		if (on_top && on_left)
			return border_hit_e::top_left;
		if (on_top && on_right)
			return border_hit_e::top_right;
		if (on_bottom && on_left)
			return border_hit_e::bottom_left;
		if (on_bottom && on_right)
			return border_hit_e::bottom_right;
		if (on_left)
			return border_hit_e::left;
		if (on_right)
			return border_hit_e::right;
		if (on_top)
			return border_hit_e::top;
		if (on_bottom)
			return border_hit_e::bottom;

		return border_hit_e::none;
	}

	brc::window_cursor_state_e cursor_for_border_hit(border_hit_e hit)
	{
		switch (hit)
		{
		case border_hit_e::left:
		case border_hit_e::right:
			return brc::window_cursor_state_e::resize_hr;
		case border_hit_e::top:
		case border_hit_e::bottom:
			return brc::window_cursor_state_e::resize_vt;
		case border_hit_e::top_left:
		case border_hit_e::bottom_right:
			return brc::window_cursor_state_e::resize_nwse;
		case border_hit_e::top_right:
		case border_hit_e::bottom_left:
			return brc::window_cursor_state_e::resize_nesw;
		default:
			return brc::window_cursor_state_e::arrow;
		}
	}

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

@interface											BrcWindow : NSWindow
@property(nonatomic, assign) brc::window_runtime_t* brcRuntime;
@property(nonatomic, strong) BrcWindowDelegate*		brcDelegate;
@property(nonatomic, assign) BOOL					brcIsAlpha;
@property(nonatomic, assign) BOOL					brcMaximized;
@property(nonatomic, assign) BOOL					brcFullscreenRequested;
@property(nonatomic, assign) BOOL					brcRestoreStyleOnExitFullscreen;
@property(nonatomic, assign) NSWindowStyleMask		brcRestoreStyleMask;
@property(nonatomic, assign) NSRect					brcRestoreFrame;
@end

@implementation BrcWindow
- (BOOL)canBecomeKeyWindow
{
	return !self.brcIsAlpha;
}

- (BOOL)canBecomeMainWindow
{
	return !self.brcIsAlpha;
}

- (BOOL)acceptsFirstResponder
{
	return !self.brcIsAlpha;
}
@end

@interface BrcMetalView : NSView
{
	border_hit_e _activeResizeHit;
	NSPoint		 _resizeStartMouse;
	NSRect		 _resizeStartFrame;
	BOOL		 _borderCursorActive;
	double		 _scrollAccumX;
	double		 _scrollAccumY;
}
@property(nonatomic, assign) brc::window_runtime_t* brcRuntime;
@property(nonatomic, weak) BrcWindow*				brcWindow;
@end

@implementation BrcMetalView

- (instancetype)initWithFrame:(NSRect)frameRect
{
	self = [super initWithFrame:frameRect];

	if (self != nil)
	{
		_activeResizeHit	= border_hit_e::none;
		_resizeStartMouse	= NSZeroPoint;
		_resizeStartFrame	= NSZeroRect;
		_borderCursorActive = NO;
		_scrollAccumX		= 0.0;
		_scrollAccumY		= 0.0;
		[self setWantsLayer:YES];
	}

	return self;
}

- (CALayer*)makeBackingLayer
{
	CAMetalLayer* layer = [CAMetalLayer layer];
	layer.contentsScale = get_primary_screen_scale();
	return layer;
}

- (BOOL)isFlipped
{
	return YES;
}

- (BOOL)acceptsFirstResponder
{
	return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event
{
	return YES;
}

- (void)updateMousePosFromEvent:(NSEvent*)event
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr)
		return;

	const NSPoint local_pt		= [self convertPoint:[event locationInWindow] fromView:nil];
	const CGFloat win_scale		= get_window_scale(self.brcWindow);
	runtime->mouse_position		= {static_cast<i16>(std::round(local_pt.x * win_scale)), static_cast<i16>(std::round(local_pt.y * win_scale))};
	runtime->mouse_position_abs = screen_pt_to_top_left_px([NSEvent mouseLocation]);
}

- (void)handleMouseButton:(NSEvent*)event down:(BOOL)down buttonNumber:(NSInteger)buttonNumber
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr)
		return;

	[self updateMousePosFromEvent:event];

	if (down && buttonNumber == 0 && runtime->style == brc::window_style_e::borderless && !runtime->has_flag(brc::window_runtime_flags_e::fullscreen))
	{
		const border_hit_e hit = hit_test_border(*runtime, runtime->mouse_position);

		if (hit != border_hit_e::none)
		{
			_activeResizeHit  = hit;
			_resizeStartMouse = [NSEvent mouseLocation];
			_resizeStartFrame = [self.brcWindow frame];
			return;
		}

		if (runtime->client_hit_test_callback != nullptr && runtime->client_hit_test_callback(*runtime, runtime->mouse_position, runtime->client_hit_test_user_data))
		{
			[self.brcWindow performWindowDragWithEvent:event];
			return;
		}
	}

	if (!down && buttonNumber == 0 && _activeResizeHit != border_hit_e::none)
	{
		_activeResizeHit = border_hit_e::none;
		return;
	}

	const u16 code = mouse_button_to_code(buttonNumber);

	if (code == BRC_KEY_UNKNOWN)
		return;

	const u16 idx = code - BRC_MOUSE_0;

	if (idx < 8)
		g_mouse_down_map[idx] = down ? true : false;

	brc::window_event_t ev = {};
	ev.type				   = brc::window_event_type_e::mouse;
	ev.sub_type			   = down ? brc::window_event_sub_type_e::press : brc::window_event_sub_type_e::release;
	ev.button			   = code;
	ev.value			   = runtime->mouse_position;
	push_event(*runtime, ev);
}

- (void)mouseDown:(NSEvent*)event
{
	[self handleMouseButton:event down:YES buttonNumber:0];
}

- (void)mouseUp:(NSEvent*)event
{
	[self handleMouseButton:event down:NO buttonNumber:0];
}

- (void)rightMouseDown:(NSEvent*)event
{
	[self handleMouseButton:event down:YES buttonNumber:1];
}

- (void)rightMouseUp:(NSEvent*)event
{
	[self handleMouseButton:event down:NO buttonNumber:1];
}

- (void)otherMouseDown:(NSEvent*)event
{
	[self handleMouseButton:event down:YES buttonNumber:[event buttonNumber]];
}

- (void)otherMouseUp:(NSEvent*)event
{
	[self handleMouseButton:event down:NO buttonNumber:[event buttonNumber]];
}

- (void)handleMouseMove:(NSEvent*)event
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr)
		return;

	if (_activeResizeHit != border_hit_e::none)
	{
		const NSPoint current = [NSEvent mouseLocation];
		const CGFloat dx	  = current.x - _resizeStartMouse.x;
		const CGFloat dy	  = current.y - _resizeStartMouse.y;
		NSRect		  frame	  = _resizeStartFrame;
		const CGFloat min_w	  = 160.0;
		const CGFloat min_h	  = 120.0;

		if (_activeResizeHit == border_hit_e::left || _activeResizeHit == border_hit_e::top_left || _activeResizeHit == border_hit_e::bottom_left)
		{
			const CGFloat new_w = std::max(min_w, frame.size.width - dx);
			frame.origin.x += frame.size.width - new_w;
			frame.size.width = new_w;
		}
		else if (_activeResizeHit == border_hit_e::right || _activeResizeHit == border_hit_e::top_right || _activeResizeHit == border_hit_e::bottom_right)
		{
			frame.size.width = std::max(min_w, frame.size.width + dx);
		}

		if (_activeResizeHit == border_hit_e::bottom || _activeResizeHit == border_hit_e::bottom_left || _activeResizeHit == border_hit_e::bottom_right)
		{
			const CGFloat new_h = std::max(min_h, frame.size.height - dy);
			frame.origin.y += frame.size.height - new_h;
			frame.size.height = new_h;
		}
		else if (_activeResizeHit == border_hit_e::top || _activeResizeHit == border_hit_e::top_left || _activeResizeHit == border_hit_e::top_right)
		{
			frame.size.height = std::max(min_h, frame.size.height + dy);
		}

		[self.brcWindow setFrame:frame display:YES];
		return;
	}

	[self updateMousePosFromEvent:event];

	if (runtime->style == brc::window_style_e::borderless && !g_cursor_state.mouse_disassoc)
	{
		const border_hit_e hit = hit_test_border(*runtime, runtime->mouse_position);

		if (hit != border_hit_e::none)
		{
			apply_cursor_shape(cursor_for_border_hit(hit));
			_borderCursorActive = YES;
		}
		else if (_borderCursorActive)
		{
			apply_cursor_shape(brc::window_cursor_state_e::arrow);
			_borderCursorActive = NO;
		}
	}

	if (g_cursor_state.confinement == brc::window_cursor_confinement_e::window && g_cursor_state.confined_window == self.brcWindow)
	{
		const NSRect  rect		= [self.brcWindow contentRectForFrameRect:[self.brcWindow frame]];
		const NSPoint mouse_loc = [NSEvent mouseLocation];
		const CGFloat clamped_x = std::clamp(mouse_loc.x, rect.origin.x, rect.origin.x + rect.size.width - 1.0);
		const CGFloat clamped_y = std::clamp(mouse_loc.y, rect.origin.y, rect.origin.y + rect.size.height - 1.0);

		if (clamped_x != mouse_loc.x || clamped_y != mouse_loc.y)
			CGWarpMouseCursorPosition(CGPointMake(clamped_x, get_primary_screen_height_pt() - clamped_y));
	}

	const i16 dx = static_cast<i16>(std::round([event deltaX]));
	const i16 dy = static_cast<i16>(std::round([event deltaY]));

	if (dx != 0 || dy != 0)
	{
		brc::window_event_t ev = {};
		ev.type				   = brc::window_event_type_e::delta;
		ev.value			   = {dx, dy};

		if (runtime->has_flag(brc::window_runtime_flags_e::high_frequency_input))
			ev.flags.set(static_cast<u8>(brc::window_event_flags_e::high_freq));

		push_event(*runtime, ev);
	}
}

- (void)mouseMoved:(NSEvent*)event
{
	[self handleMouseMove:event];
}

- (void)mouseDragged:(NSEvent*)event
{
	[self handleMouseMove:event];
}

- (void)rightMouseDragged:(NSEvent*)event
{
	[self handleMouseMove:event];
}

- (void)otherMouseDragged:(NSEvent*)event
{
	[self handleMouseMove:event];
}

- (void)scrollWheel:(NSEvent*)event
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr)
		return;

	[self updateMousePosFromEvent:event];

	double dx = [event scrollingDeltaX];
	double dy = [event scrollingDeltaY];

	if ([event hasPreciseScrollingDeltas])
	{
		_scrollAccumX += dx / 10.0;
		_scrollAccumY += dy / 10.0;
		const i16 step_x = static_cast<i16>(std::trunc(_scrollAccumX));
		const i16 step_y = static_cast<i16>(std::trunc(_scrollAccumY));
		_scrollAccumX -= step_x;
		_scrollAccumY -= step_y;

		if (step_x == 0 && step_y == 0)
			return;

		brc::window_event_t ev = {};
		ev.type				   = brc::window_event_type_e::wheel;
		ev.value			   = {step_x, step_y};
		push_event(*runtime, ev);
		return;
	}

	const i16 step_x = static_cast<i16>(std::round(dx));
	const i16 step_y = static_cast<i16>(std::round(dy));

	if (step_x == 0 && step_y == 0)
		return;

	brc::window_event_t ev = {};
	ev.type				   = brc::window_event_type_e::wheel;
	ev.value			   = {step_x, step_y};
	push_event(*runtime, ev);
}

- (void)keyDown:(NSEvent*)event
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr)
		return;

	const u16  code	  = static_cast<u16>([event keyCode]);
	const bool repeat = [event isARepeat] != NO;

	if (code < 256)
		g_key_down_map[code] = true;

	brc::window_event_t ev = {};
	ev.type				   = brc::window_event_type_e::key;
	ev.sub_type			   = repeat ? brc::window_event_sub_type_e::repeat : brc::window_event_sub_type_e::press;
	ev.button			   = code;
	push_event(*runtime, ev);
}

- (void)keyUp:(NSEvent*)event
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr)
		return;

	const u16 code = static_cast<u16>([event keyCode]);

	if (code < 256)
		g_key_down_map[code] = false;

	brc::window_event_t ev = {};
	ev.type				   = brc::window_event_type_e::key;
	ev.sub_type			   = brc::window_event_sub_type_e::release;
	ev.button			   = code;
	push_event(*runtime, ev);
}

- (void)flagsChanged:(NSEvent*)event
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr)
		return;

	const u16				   code	 = static_cast<u16>([event keyCode]);
	const NSEventModifierFlags flags = [event modifierFlags];
	bool					   down	 = false;

	switch (code)
	{
	case BRC_KEY_LSHIFT:
	case BRC_KEY_RSHIFT:
		down = (flags & NSEventModifierFlagShift) != 0;
		break;
	case BRC_KEY_LCTRL:
	case BRC_KEY_RCTRL:
		down = (flags & NSEventModifierFlagControl) != 0;
		break;
	case BRC_KEY_LALT:
	case BRC_KEY_RALT:
		down = (flags & NSEventModifierFlagOption) != 0;
		break;
	case BRC_KEY_LGUI:
	case BRC_KEY_RGUI:
		down = (flags & NSEventModifierFlagCommand) != 0;
		break;
	case BRC_KEY_CAPSLOCK:
		down = (flags & NSEventModifierFlagCapsLock) != 0;
		break;
	default:
		down = (flags & NSEventModifierFlagDeviceIndependentFlagsMask) > (g_last_modifiers & NSEventModifierFlagDeviceIndependentFlagsMask);
		break;
	}

	g_last_modifiers = flags;

	if (code < 256)
		g_key_down_map[code] = down;

	brc::window_event_t ev = {};
	ev.type				   = brc::window_event_type_e::key;
	ev.sub_type			   = down ? brc::window_event_sub_type_e::press : brc::window_event_sub_type_e::release;
	ev.button			   = code;
	push_event(*runtime, ev);
}

@end

@interface											BrcWindowDelegate : NSObject <NSWindowDelegate>
@property(nonatomic, assign) brc::window_runtime_t* brcRuntime;
@end

@implementation BrcWindowDelegate

- (void)syncGeometry:(NSWindow*)window emitResize:(BOOL)emitResize emitRepos:(BOOL)emitRepos
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr || window == nil)
		return;

	const CGFloat		 scale	  = get_window_scale(window);
	const NSRect		 frame	  = [window frame];
	const NSRect		 content  = [[window contentView] bounds];
	const brc::vec2u16_t new_size = {static_cast<u16>(std::round(content.size.width * scale)), static_cast<u16>(std::round(content.size.height * scale))};
	const brc::vec2u16_t true_sz  = {static_cast<u16>(std::round(frame.size.width * scale)), static_cast<u16>(std::round(frame.size.height * scale))};
	const brc::vec2i16_t new_pos  = screen_pt_to_top_left_px(NSMakePoint(frame.origin.x, frame.origin.y + frame.size.height));

	if ([window contentView] != nil && [[window contentView].layer isKindOfClass:[CAMetalLayer class]])
	{
		CAMetalLayer* metal_layer = (CAMetalLayer*)[window contentView].layer;
		metal_layer.contentsScale = scale;
		metal_layer.drawableSize  = CGSizeMake(new_size.x, new_size.y);
	}

	const brc::monitor_info_t mi = fetch_monitor_info([window screen] != nil ? [window screen] : [NSScreen mainScreen]);

	if (runtime->monitor_info.device_hash != mi.device_hash || runtime->monitor_info.dpi != mi.dpi)
		runtime->monitor_info = mi;

	if (emitRepos)
	{
		runtime->pos = new_pos;
		push_event(*runtime, {.value = runtime->pos, .type = brc::window_event_type_e::repos});
	}

	if (emitResize)
	{
		const bool minimized		  = [window isMiniaturized] != NO;
		const bool fullscreen		  = ([window styleMask] & NSWindowStyleMaskFullScreen) != 0;
		BrcWindow* brc_win			  = [window isKindOfClass:[BrcWindow class]] ? (BrcWindow*)window : nil;
		const bool maximized		  = !fullscreen && (brc_win != nil ? (brc_win.brcMaximized != NO) : ([window isZoomed] != NO));
		const bool minimized_changed  = runtime->has_flag(brc::window_runtime_flags_e::minimized) != minimized;
		const bool maximized_changed  = runtime->has_flag(brc::window_runtime_flags_e::maximized) != maximized;
		const bool fullscreen_changed = runtime->has_flag(brc::window_runtime_flags_e::fullscreen) != fullscreen;

		runtime->set_flag(brc::window_runtime_flags_e::minimized, minimized);
		runtime->set_flag(brc::window_runtime_flags_e::maximized, maximized);
		runtime->set_flag(brc::window_runtime_flags_e::fullscreen, fullscreen);

		if (runtime->size.x != new_size.x || runtime->size.y != new_size.y || minimized_changed || maximized_changed || fullscreen_changed)
		{
			runtime->size	   = new_size;
			runtime->true_size = true_sz;
			push_event(*runtime, {.value = {static_cast<i16>(new_size.x), static_cast<i16>(new_size.y)}, .type = brc::window_event_type_e::resize});
		}
	}
}

- (BOOL)windowShouldClose:(NSWindow*)sender
{
	if (self.brcRuntime != nullptr)
		self.brcRuntime->set_flag(brc::window_runtime_flags_e::close_requested);

	return NO;
}

- (void)windowDidResize:(NSNotification*)notification
{
	[self syncGeometry:[notification object] emitResize:YES emitRepos:NO];
}

- (void)windowDidMove:(NSNotification*)notification
{
	[self syncGeometry:[notification object] emitResize:NO emitRepos:YES];
}

- (void)windowDidMiniaturize:(NSNotification*)notification
{
	[self syncGeometry:[notification object] emitResize:YES emitRepos:NO];
}

- (void)windowDidDeminiaturize:(NSNotification*)notification
{
	[self syncGeometry:[notification object] emitResize:YES emitRepos:NO];
}

- (void)windowDidEnterFullScreen:(NSNotification*)notification
{
	NSWindow*  window  = [notification object];
	BrcWindow* brc_win = [window isKindOfClass:[BrcWindow class]] ? (BrcWindow*)window : nil;

	if (brc_win != nil)
	{
		brc_win.brcFullscreenRequested = NO;
		brc_win.brcMaximized		   = NO;
	}

	[self syncGeometry:window emitResize:YES emitRepos:YES];
}

- (void)windowDidExitFullScreen:(NSNotification*)notification
{
	NSWindow*  window  = [notification object];
	BrcWindow* brc_win = [window isKindOfClass:[BrcWindow class]] ? (BrcWindow*)window : nil;

	if (brc_win != nil)
	{
		brc_win.brcFullscreenRequested = NO;

		if (brc_win.brcRestoreStyleOnExitFullscreen)
		{
			brc_win.brcRestoreStyleOnExitFullscreen = NO;
			[brc_win setStyleMask:brc_win.brcRestoreStyleMask];
		}
	}

	[self syncGeometry:window emitResize:YES emitRepos:YES];
}

- (void)windowDidFailToEnterFullScreen:(NSWindow*)window
{
	BrcWindow* brc_win = [window isKindOfClass:[BrcWindow class]] ? (BrcWindow*)window : nil;

	if (brc_win != nil)
	{
		brc_win.brcFullscreenRequested = NO;

		if (brc_win.brcRestoreStyleOnExitFullscreen)
		{
			brc_win.brcRestoreStyleOnExitFullscreen = NO;
			[brc_win setStyleMask:brc_win.brcRestoreStyleMask];
		}
	}
}

- (void)windowDidFailToExitFullScreen:(NSWindow*)window
{
	BrcWindow* brc_win = [window isKindOfClass:[BrcWindow class]] ? (BrcWindow*)window : nil;

	if (brc_win != nil)
		brc_win.brcFullscreenRequested = NO;
}

- (void)windowDidBecomeKey:(NSNotification*)notification
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr)
		return;

	NSWindow* window = [notification object];
	runtime->set_flag(brc::window_runtime_flags_e::has_focus, true);
	apply_cursor_confinement(window, runtime->cursor_confinement, runtime->cursor_confinement_position);
	apply_cursor_visibility(runtime->cursor_visible);
	push_event(*runtime, {.type = brc::window_event_type_e::focus, .sub_type = brc::window_event_sub_type_e::press});
}

- (void)windowDidResignKey:(NSNotification*)notification
{
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr)
		return;

	runtime->set_flag(brc::window_runtime_flags_e::has_focus, false);
	release_cursor_confinement();
	apply_cursor_visibility(true);
	push_event(*runtime, {.type = brc::window_event_type_e::focus, .sub_type = brc::window_event_sub_type_e::release});
}

- (void)windowDidChangeBackingProperties:(NSNotification*)notification
{
	NSWindow*			   window  = [notification object];
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr || window == nil)
		return;

	[self syncGeometry:window emitResize:YES emitRepos:NO];
	push_event(*runtime, {.type = brc::window_event_type_e::display_change});
}

- (void)windowDidChangeScreen:(NSNotification*)notification
{
	NSWindow*			   window  = [notification object];
	brc::window_runtime_t* runtime = self.brcRuntime;

	if (runtime == nullptr || window == nil)
		return;

	[self syncGeometry:window emitResize:YES emitRepos:YES];
	push_event(*runtime, {.type = brc::window_event_type_e::display_change});
}

@end

namespace brc
{
	void process_t::init()
	{
		@autoreleasepool
		{
			[NSApplication sharedApplication];
			[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
			[NSApp finishLaunching];
			[NSApp activateIgnoringOtherApps:YES];
		}
	}

	void process_t::uninit()
	{
		@autoreleasepool
		{
			release_cursor_confinement();
			apply_cursor_visibility(true);
		}
	}

	void process_t::pump_os_messages()
	{
		@autoreleasepool
		{
			for (;;)
			{
				NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate distantPast] inMode:NSDefaultRunLoopMode dequeue:YES];

				if (event == nil)
					break;

				[NSApp sendEvent:event];
			}

			[NSApp updateWindows];
		}
	}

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

	void process_t::get_all_monitors(vector_t<monitor_info_t>& out)
	{
		@autoreleasepool
		{
			NSArray<NSScreen*>* screens = [NSScreen screens];

			if (screens == nil)
				return;

			for (NSScreen* screen in screens)
				out.push_back(fetch_monitor_info(screen));
		}
	}

	const monitor_info_t& process_t::find_primary_monitor(const vector_t<monitor_info_t>& monitors)
	{
		BRC_ASSERT(!monitors.empty());

		for (const monitor_info_t& monitor : monitors)
		{
			if (monitor.is_primary)
				return monitor;
		}

		return monitors[0];
	}

	char process_t::get_character_from_key(u32 key)
	{
		if (key >= 128u)
			return 0;

		TISInputSourceRef keyboard = TISCopyCurrentKeyboardLayoutInputSource();

		if (keyboard == nullptr)
			return 0;

		CFDataRef layout_data = static_cast<CFDataRef>(TISGetInputSourceProperty(keyboard, kTISPropertyUnicodeKeyLayoutData));

		if (layout_data == nullptr)
		{
			CFRelease(keyboard);
			return 0;
		}

		const UCKeyboardLayout*	   layout	   = reinterpret_cast<const UCKeyboardLayout*>(CFDataGetBytePtr(layout_data));
		const NSEventModifierFlags ns_mods	   = [NSEvent modifierFlags];
		UInt32					   carbon_mods = 0;

		if ((ns_mods & NSEventModifierFlagShift) != 0)
			carbon_mods |= shiftKey;
		if ((ns_mods & NSEventModifierFlagOption) != 0)
			carbon_mods |= optionKey;
		if ((ns_mods & NSEventModifierFlagControl) != 0)
			carbon_mods |= controlKey;
		if ((ns_mods & NSEventModifierFlagCapsLock) != 0)
			carbon_mods |= alphaLock;

		UInt32		   dead_key_state = 0;
		UniChar		   chars[4]		  = {};
		UniCharCount   actual_length  = 0;
		const OSStatus status		  = UCKeyTranslate(layout, static_cast<UInt16>(key), kUCKeyActionDown, (carbon_mods >> 8) & 0xFFu, LMGetKbdType(), kUCKeyTranslateNoDeadKeysBit, &dead_key_state, 4, &actual_length, chars);

		CFRelease(keyboard);

		if (status != noErr || actual_length == 0 || chars[0] > 0x7Fu)
			return 0;

		return static_cast<char>(chars[0]);
	}

	u16 process_t::get_character_mask_from_key(u32 keycode, char ch)
	{
		u16					mask = 0;
		const unsigned char uc	 = static_cast<unsigned char>(ch);

		if (ch == ' ')
			mask |= static_cast<u16>(character_mask_e::whitespace);
		else if (std::isalnum(uc) != 0)
		{
			const bool is_kp_digit = keycode == BRC_KEY_KP_0 || keycode == BRC_KEY_KP_1 || keycode == BRC_KEY_KP_2 || keycode == BRC_KEY_KP_3 || keycode == BRC_KEY_KP_4 || keycode == BRC_KEY_KP_5 || keycode == BRC_KEY_KP_6 || keycode == BRC_KEY_KP_7 ||
									 keycode == BRC_KEY_KP_8 || keycode == BRC_KEY_KP_9;

			if (std::isdigit(uc) != 0 || is_kp_digit)
				mask |= static_cast<u16>(character_mask_e::number);
			else
				mask |= static_cast<u16>(character_mask_e::letter);
		}
		else if (std::ispunct(uc) != 0)
		{
			mask |= static_cast<u16>(character_mask_e::symbol);

			if (ch == '-' || ch == '+' || ch == '*' || ch == '/')
				mask |= static_cast<u16>(character_mask_e::op);

			if (ch == '-' || ch == '+')
				mask |= static_cast<u16>(character_mask_e::sign);
		}
		else
			mask |= static_cast<u16>(character_mask_e::control);

		if (ch == '.' || ch == ',')
			mask |= static_cast<u16>(character_mask_e::separator);

		constexpr u16 printable_mask =
			static_cast<u16>(character_mask_e::letter) | static_cast<u16>(character_mask_e::number) | static_cast<u16>(character_mask_e::whitespace) | static_cast<u16>(character_mask_e::separator) | static_cast<u16>(character_mask_e::symbol);

		if ((mask & printable_mask) != 0)
			mask |= static_cast<u16>(character_mask_e::printable);

		return mask;
	}

	bool process_t::is_key_down(input_code_e key)
	{
		const u16 code = static_cast<u16>(key);

		if (code >= BRC_MOUSE_0 && code <= BRC_MOUSE_LAST)
			return is_mouse_down(key);

		if (code >= 128u)
			return false;

		const bool down		 = CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, static_cast<CGKeyCode>(code));
		g_key_down_map[code] = down;
		return down;
	}

	bool process_t::is_mouse_down(input_code_e button)
	{
		const u16 code = static_cast<u16>(button);

		if (code < BRC_MOUSE_0 || code > BRC_MOUSE_LAST)
			return false;

		const u16		 idx  = code - BRC_MOUSE_0;
		const NSUInteger mask = [NSEvent pressedMouseButtons];
		const bool		 down = (mask & (1ull << idx)) != 0;
		g_mouse_down_map[idx] = down;
		return down;
	}

	vec2i16_t process_t::get_cursor_position()
	{
		@autoreleasepool
		{
			return screen_pt_to_top_left_px([NSEvent mouseLocation]);
		}
	}

	void process_t::set_cursor_position(void* window_handle, const vec2i16_t& position)
	{
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			NSWindow*	  window	   = (__bridge NSWindow*)window_handle;
			const NSRect  content_rect = [window contentRectForFrameRect:[window frame]];
			const CGFloat primary_h	   = get_primary_screen_height_pt();
			const CGFloat win_scale	   = get_window_scale(window);
			const CGFloat top_y		   = primary_h - (content_rect.origin.y + content_rect.size.height);
			const CGPoint target	   = CGPointMake(content_rect.origin.x + static_cast<CGFloat>(position.x) / win_scale, top_y + static_cast<CGFloat>(position.y) / win_scale);
			CGWarpMouseCursorPosition(target);
		}
	}

	bool process_t::create_window(const char* title, const vec2i16_t& pos, const vec2u16_t& size, window_style_e window_style, f32 window_alpha, bool always_on_top, window_runtime_t& runtime)
	{
		@autoreleasepool
		{
			const CGFloat scale	 = get_primary_screen_scale();
			const CGFloat pt_w	 = static_cast<CGFloat>(size.x) / scale;
			const CGFloat pt_h	 = static_cast<CGFloat>(size.y) / scale;
			const NSPoint top_pt = top_left_px_to_screen_pt(pos);
			const NSRect  rect	 = NSMakeRect(top_pt.x, top_pt.y - pt_h, pt_w, pt_h);

			NSWindowStyleMask style_mask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;

			if (window_style == window_style_e::borderless)
				style_mask = NSWindowStyleMaskBorderless | NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable;
			else if (window_style == window_style_e::alpha)
				style_mask = NSWindowStyleMaskBorderless;

			BrcWindow* window = [[BrcWindow alloc] initWithContentRect:rect styleMask:style_mask backing:NSBackingStoreBuffered defer:NO];

			if (window == nil)
			{
				BRC_ERR("failed to create NSWindow");
				return false;
			}

			window.brcRuntime = &runtime;
			window.brcIsAlpha = window_style == window_style_e::alpha;
			[window setReleasedWhenClosed:NO];
			[window setAcceptsMouseMovedEvents:YES];

			if (title != nullptr)
				[window setTitle:[NSString stringWithUTF8String:title]];

			if (window_style == window_style_e::alpha)
			{
				[window setOpaque:NO];
				[window setBackgroundColor:[NSColor clearColor]];
				[window setAlphaValue:window_alpha];
				[window setIgnoresMouseEvents:YES];
				[window setHasShadow:NO];
			}

			if (window_style == window_style_e::app_window)
				[window setCollectionBehavior:[window collectionBehavior] | NSWindowCollectionBehaviorFullScreenPrimary];

			if (always_on_top)
				[window setLevel:NSFloatingWindowLevel];

			BrcMetalView* view = [[BrcMetalView alloc] initWithFrame:NSMakeRect(0.0, 0.0, pt_w, pt_h)];
			view.brcRuntime	   = &runtime;
			view.brcWindow	   = window;
			[window setContentView:view];

			BrcWindowDelegate* delegate = [[BrcWindowDelegate alloc] init];
			delegate.brcRuntime			= &runtime;
			window.brcDelegate			= delegate;
			[window setDelegate:delegate];

			const CGFloat win_scale	  = get_window_scale(window);
			CAMetalLayer* metal_layer = (CAMetalLayer*)view.layer;
			metal_layer.contentsScale = win_scale;
			metal_layer.drawableSize  = CGSizeMake(std::round(pt_w * win_scale), std::round(pt_h * win_scale));

			runtime.window_handle	= (__bridge_retained void*)window;
			runtime.platform_handle = (__bridge void*)metal_layer;
			runtime.monitor_info	= fetch_monitor_info([window screen] != nil ? [window screen] : [NSScreen mainScreen]);
			runtime.pos				= pos;
			runtime.size			= {static_cast<u16>(std::round(pt_w * win_scale)), static_cast<u16>(std::round(pt_h * win_scale))};
			runtime.true_size		= {static_cast<u16>(std::round(window.frame.size.width * win_scale)), static_cast<u16>(std::round(window.frame.size.height * win_scale))};
			runtime.style			= window_style;
			runtime.is_hidden		= false;

			if (window_style == window_style_e::alpha)
				[window orderFront:nil];
			else
				[window makeKeyAndOrderFront:nil];

			return true;
		}
	}

	void process_t::destroy_window(void* window_handle)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window = (__bridge_transfer BrcWindow*)window_handle;

			if (g_cursor_state.confined_window == window)
				release_cursor_confinement();

			if ([window.contentView isKindOfClass:[BrcMetalView class]])
				((BrcMetalView*)window.contentView).brcRuntime = nullptr;

			if ([window.delegate isKindOfClass:[BrcWindowDelegate class]])
				((BrcWindowDelegate*)window.delegate).brcRuntime = nullptr;

			window.brcRuntime = nullptr;
			[window setDelegate:nil];
			window.brcDelegate = nil;
			[window orderOut:nil];
			[window close];
		}
	}

	void process_t::set_window_runtime(void* window_handle, window_runtime_t& runtime)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;
			window.brcRuntime = &runtime;

			if ([window.contentView isKindOfClass:[BrcMetalView class]])
				((BrcMetalView*)window.contentView).brcRuntime = &runtime;

			if ([window.delegate isKindOfClass:[BrcWindowDelegate class]])
				((BrcWindowDelegate*)window.delegate).brcRuntime = &runtime;
		}
	}

	void process_t::set_window_size(void* window_handle, const vec2u16_t& size, window_style_e style)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;

			if (window.brcMaximized || ([window styleMask] & NSWindowStyleMaskFullScreen) != 0)
				return;

			const CGFloat scale = get_window_scale(window);
			const CGFloat pt_w	= static_cast<CGFloat>(size.x) / scale;
			const CGFloat pt_h	= static_cast<CGFloat>(size.y) / scale;
			NSRect		  frame = [window frame];
			const CGFloat top_y = frame.origin.y + frame.size.height;
			const NSRect  new_c = NSMakeRect(frame.origin.x, top_y - pt_h, pt_w, pt_h);
			const NSRect  new_f = [window frameRectForContentRect:new_c];
			[window setFrame:new_f display:YES];
		}
	}

	void process_t::set_window_position(void* window_handle, const vec2i16_t& pos)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			NSWindow*	  window = (__bridge NSWindow*)window_handle;
			const NSPoint top_pt = top_left_px_to_screen_pt(pos);
			[window setFrameTopLeftPoint:top_pt];
		}
	}

	void process_t::set_window_visible(void* window_handle, bool visible)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;

			if (window.brcRuntime != nullptr)
				window.brcRuntime->is_hidden = !visible;

			if (visible)
				[window orderFront:nil];
			else
				[window orderOut:nil];
		}
	}

	void process_t::set_window_style(void* window_handle, const vec2u16_t& size, window_style_e style)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow*		  window	 = (__bridge BrcWindow*)window_handle;
			NSWindowStyleMask style_mask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;

			if (style == window_style_e::borderless)
				style_mask = NSWindowStyleMaskBorderless | NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable;
			else if (style == window_style_e::alpha)
				style_mask = NSWindowStyleMaskBorderless;

			window.brcIsAlpha = style == window_style_e::alpha;
			[window setStyleMask:style_mask];

			if (style == window_style_e::alpha)
			{
				[window setOpaque:NO];
				[window setBackgroundColor:[NSColor clearColor]];
				[window setAlphaValue:0.5];
				[window setIgnoresMouseEvents:YES];
				[window setLevel:NSFloatingWindowLevel];
			}
			else
			{
				[window setOpaque:YES];
				[window setAlphaValue:1.0];
				[window setIgnoresMouseEvents:NO];
				[window setLevel:NSNormalWindowLevel];
			}

			if (window.brcRuntime != nullptr)
				window.brcRuntime->style = style;

			set_window_size(window_handle, size, style);
		}
	}

	void process_t::minimize_window(void* window_handle)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			NSWindow* window = (__bridge NSWindow*)window_handle;
			[window miniaturize:nil];
		}
	}

	void process_t::toggle_maximize_window(void* window_handle)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;
			set_window_maximized(window_handle, !window.brcMaximized);
		}
	}

	void process_t::set_window_maximized(void* window_handle, bool maximized)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;

			if (([window styleMask] & NSWindowStyleMaskFullScreen) != 0)
				return;

			if (window.brcMaximized == (maximized ? YES : NO))
				return;

			if (maximized)
			{
				window.brcRestoreFrame = [window frame];
				window.brcMaximized	   = YES;
				NSScreen* screen	   = [window screen] != nil ? [window screen] : [NSScreen mainScreen];

				if (screen != nil)
					[window setFrame:screen.visibleFrame display:YES];
			}
			else
			{
				window.brcMaximized = NO;

				if (!NSIsEmptyRect(window.brcRestoreFrame))
					[window setFrame:window.brcRestoreFrame display:YES];
			}
		}
	}

	void process_t::set_window_fullscreen(void* window_handle, bool fullscreen)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window		 = (__bridge BrcWindow*)window_handle;
			const BOOL is_fullscreen = ([window styleMask] & NSWindowStyleMaskFullScreen) != 0;

			if (fullscreen)
			{
				if (is_fullscreen || window.brcFullscreenRequested)
					return;

				window.brcFullscreenRequested = YES;
				window.brcMaximized			  = NO;

				if (([window styleMask] & NSWindowStyleMaskTitled) == 0)
				{
					NSString* title						   = [window title];
					window.brcRestoreStyleMask			   = [window styleMask];
					window.brcRestoreStyleOnExitFullscreen = YES;
					[window setStyleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable];

					if (title != nil)
						[window setTitle:title];
				}

				[window setCollectionBehavior:[window collectionBehavior] | NSWindowCollectionBehaviorFullScreenPrimary];
				[NSApp activateIgnoringOtherApps:YES];
				[window makeKeyAndOrderFront:nil];
				[window toggleFullScreen:nil];
			}
			else
			{
				window.brcFullscreenRequested = NO;

				if (!is_fullscreen)
					return;

				[window toggleFullScreen:nil];
			}
		}
	}

	void process_t::bring_to_front(void* window_handle)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			NSWindow* window = (__bridge NSWindow*)window_handle;
			[NSApp activateIgnoringOtherApps:YES];
			[window makeKeyAndOrderFront:nil];
		}
	}

	void process_t::set_cursor_confinement(void* window_handle, window_cursor_confinement_e conf)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;

			if (window.brcRuntime != nullptr)
			{
				window.brcRuntime->cursor_confinement = conf;

				if (window.brcRuntime->has_flag(window_runtime_flags_e::has_focus))
					apply_cursor_confinement(window, conf, window.brcRuntime->cursor_confinement_position);
			}
		}
	}

	void process_t::set_cursor_confinement_position(void* window_handle, const vec2i16_t& position)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;

			if (window.brcRuntime != nullptr)
			{
				window.brcRuntime->cursor_confinement_position = position;

				if (window.brcRuntime->has_flag(window_runtime_flags_e::has_focus) && window.brcRuntime->cursor_confinement == window_cursor_confinement_e::position)
					apply_cursor_confinement(window, window.brcRuntime->cursor_confinement, position);
			}
		}
	}

	void process_t::set_cursor_state(window_cursor_state_e state)
	{
		@autoreleasepool
		{
			apply_cursor_shape(state);
		}
	}

	void process_t::set_cursor_visible(void* window_handle, bool visible)
	{
		if (window_handle == nullptr)
			return;

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;

			if (window.brcRuntime != nullptr)
			{
				window.brcRuntime->cursor_visible = visible;

				if (window.brcRuntime->has_flag(window_runtime_flags_e::has_focus))
					apply_cursor_visibility(visible);
			}
		}
	}
}
