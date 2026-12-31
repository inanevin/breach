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
#include "core/platform/window_util.hpp"
#include "core/io/assert.hpp"
#include "core/io/log.hpp"
#include "core/common/hashing.hpp"

#include <algorithm>
#include <cmath>

#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/CAMetalLayer.h>

@class BrcWindowDelegate;

namespace
{
	struct osx_cursor_state_t
	{
		bool							 cursor_hidden	 = false;
		bool							 mouse_disassoc	 = false;
		brc::window_cursor_confinement_e confinement	 = brc::window_cursor_confinement_e::none;
		NSWindow*						 confined_window = nil;
	};

	osx_cursor_state_t	 g_cursor_state	  = {};
	NSEventModifierFlags g_last_modifiers = 0;

	CGFloat get_primary_screen_height_pt()
	{
		NSArray<NSScreen*>* screens = [NSScreen screens];

		if (screens.count == 0)
			return 0.0;

		return screens[0].frame.size.height;
	}

	CGFloat get_primary_screen_scale()
	{
		NSArray<NSScreen*>* screens = [NSScreen screens];

		if (screens.count == 0)
			return 1.0;

		const CGFloat scale = screens[0].backingScaleFactor;
		return scale > 0.0 ? scale : 1.0;
	}

	CGFloat get_window_scale(NSWindow* window)
	{
		const CGFloat scale = window.backingScaleFactor;
		return scale > 0.0 ? scale : get_primary_screen_scale();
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
		info.is_primary			  = screen == screens.firstObject;

		NSNumber* screen_number = screen.deviceDescription[@"NSScreenNumber"];
		const u32 display_id	= screen_number != nil ? [screen_number unsignedIntValue] : 0u;
		info.device_hash		= brc::hashing_t::hash_u64(&display_id, sizeof(display_id));
		return info;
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

	CGPoint client_px_to_cg_pt(NSWindow* window, const brc::vec2i16_t& position)
	{
		const NSRect  content = [window contentRectForFrameRect:window.frame];
		const CGFloat scale	  = get_window_scale(window);
		const CGFloat top_y	  = get_primary_screen_height_pt() - NSMaxY(content);
		return CGPointMake(NSMinX(content) + position.x / scale, top_y + position.y / scale);
	}

	void apply_cursor_confinement(NSWindow* window, brc::window_cursor_confinement_e conf, brc::vec2i16_t pos)
	{
		if (conf == brc::window_cursor_confinement_e::none || window == nil)
		{
			release_cursor_confinement();
			return;
		}

		g_cursor_state.confinement	   = conf;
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

		CGPoint warp_pt = CGPointZero;

		if (conf == brc::window_cursor_confinement_e::center)
		{
			const NSRect content = [window contentRectForFrameRect:window.frame];
			warp_pt				 = CGPointMake(NSMidX(content), get_primary_screen_height_pt() - NSMidY(content));
		}
		else if (conf == brc::window_cursor_confinement_e::position)
		{
			warp_pt = client_px_to_cg_pt(window, pos);
		}
		else
		{
			const NSPoint mouse_loc = [NSEvent mouseLocation];
			warp_pt					= CGPointMake(mouse_loc.x, get_primary_screen_height_pt() - mouse_loc.y);
		}

		CGWarpMouseCursorPosition(warp_pt);
		CGAssociateMouseAndMouseCursorPosition(false);
		g_cursor_state.mouse_disassoc = true;
	}

	enum border_hit_e : u8
	{
		none   = 0,
		left   = 1 << 0,
		right  = 1 << 1,
		top	   = 1 << 2,
		bottom = 1 << 3,
	};

	u8 hit_test_border(const brc::window_runtime_t& runtime, brc::vec2i16_t client_px)
	{
		if (runtime.style != brc::window_style_e::borderless || runtime.has_flag(brc::window_runtime_flags_e::maximized) || runtime.has_flag(brc::window_runtime_flags_e::fullscreen))
			return border_hit_e::none;

		const i32 border = std::max<i32>(runtime.resize_border_width, static_cast<i32>(std::round(6.0f * runtime.monitor_info.dpi_scale)));
		u8		  hit	 = border_hit_e::none;

		if (client_px.x >= 0 && client_px.x < border)
			hit |= border_hit_e::left;
		else if (client_px.x >= runtime.size.x - border && client_px.x <= runtime.size.x)
			hit |= border_hit_e::right;

		if (client_px.y >= 0 && client_px.y < border)
			hit |= border_hit_e::top;
		else if (client_px.y >= runtime.size.y - border && client_px.y <= runtime.size.y)
			hit |= border_hit_e::bottom;

		return hit;
	}

	brc::window_cursor_state_e cursor_for_border_hit(u8 hit)
	{
		switch (hit)
		{
		case border_hit_e::left:
		case border_hit_e::right:
			return brc::window_cursor_state_e::resize_hr;
		case border_hit_e::top:
		case border_hit_e::bottom:
			return brc::window_cursor_state_e::resize_vt;
		case border_hit_e::top | border_hit_e::left:
		case border_hit_e::bottom | border_hit_e::right:
			return brc::window_cursor_state_e::resize_nwse;
		case border_hit_e::top | border_hit_e::right:
		case border_hit_e::bottom | border_hit_e::left:
			return brc::window_cursor_state_e::resize_nesw;
		default:
			return brc::window_cursor_state_e::arrow;
		}
	}

	NSWindowStyleMask get_style_mask(brc::window_style_e style)
	{
		if (style == brc::window_style_e::alpha)
			return NSWindowStyleMaskBorderless;

		if (style == brc::window_style_e::borderless)
			return NSWindowStyleMaskBorderless | NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable;

		return NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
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
	u8		_activeResizeHit;
	NSPoint _resizeStartMouse;
	NSRect	_resizeStartFrame;
	BOOL	_borderCursorActive;
	double	_scrollAccumX;
	double	_scrollAccumY;
}
@end

@implementation BrcMetalView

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

- (brc::vec2i16_t)mousePositionFromEvent:(NSEvent*)event
{
	const NSPoint local = [self convertPoint:event.locationInWindow fromView:nil];
	const CGFloat scale = get_window_scale(self.window);
	return {static_cast<i16>(std::round(local.x * scale)), static_cast<i16>(std::round(local.y * scale))};
}

- (void)handleMouseButton:(NSEvent*)event down:(BOOL)down buttonNumber:(NSInteger)buttonNumber
{
	brc::window_runtime_t* runtime = ((BrcWindow*)self.window).brcRuntime;

	if (runtime == nullptr)
		return;

	runtime->mouse_position = [self mousePositionFromEvent:event];

	if (down && buttonNumber == 0 && runtime->style == brc::window_style_e::borderless && !runtime->has_flag(brc::window_runtime_flags_e::fullscreen))
	{
		const u8 hit = hit_test_border(*runtime, runtime->mouse_position);

		if (hit != border_hit_e::none)
		{
			_activeResizeHit  = hit;
			_resizeStartMouse = [NSEvent mouseLocation];
			_resizeStartFrame = [self.window frame];
			return;
		}

		if (runtime->client_hit_test_callback != nullptr && runtime->client_hit_test_callback(*runtime, runtime->mouse_position, runtime->client_hit_test_user_data))
		{
			[self.window performWindowDragWithEvent:event];
			return;
		}
	}

	if (!down && buttonNumber == 0 && _activeResizeHit != border_hit_e::none)
	{
		_activeResizeHit = border_hit_e::none;
		return;
	}

	if (buttonNumber < 0 || buttonNumber >= brc::window_util::MOUSE_BUTTON_COUNT)
		return;

	runtime->push_event({
		.value	  = runtime->mouse_position,
		.button	  = static_cast<u16>(brc::window_util::MOUSE_BUTTONS[buttonNumber]),
		.type	  = brc::window_event_type_e::mouse,
		.sub_type = down ? brc::window_event_sub_type_e::press : brc::window_event_sub_type_e::release,
	});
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
	brc::window_runtime_t* runtime = ((BrcWindow*)self.window).brcRuntime;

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

		if ((_activeResizeHit & border_hit_e::left) != 0)
		{
			const CGFloat new_w = std::max(min_w, frame.size.width - dx);
			frame.origin.x += frame.size.width - new_w;
			frame.size.width = new_w;
		}
		else if ((_activeResizeHit & border_hit_e::right) != 0)
			frame.size.width = std::max(min_w, frame.size.width + dx);

		if ((_activeResizeHit & border_hit_e::bottom) != 0)
		{
			const CGFloat new_h = std::max(min_h, frame.size.height - dy);
			frame.origin.y += frame.size.height - new_h;
			frame.size.height = new_h;
		}
		else if ((_activeResizeHit & border_hit_e::top) != 0)
			frame.size.height = std::max(min_h, frame.size.height + dy);

		[self.window setFrame:frame display:YES];
		return;
	}

	runtime->mouse_position = [self mousePositionFromEvent:event];

	if (runtime->style == brc::window_style_e::borderless && !g_cursor_state.mouse_disassoc)
	{
		const u8 hit = hit_test_border(*runtime, runtime->mouse_position);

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

	if (g_cursor_state.confinement == brc::window_cursor_confinement_e::window && g_cursor_state.confined_window == self.window)
	{
		const NSRect  rect		= [self.window contentRectForFrameRect:[self.window frame]];
		const NSPoint mouse_loc = [NSEvent mouseLocation];
		const CGFloat clamped_x = std::clamp(mouse_loc.x, rect.origin.x, rect.origin.x + rect.size.width - 1.0);
		const CGFloat clamped_y = std::clamp(mouse_loc.y, rect.origin.y, rect.origin.y + rect.size.height - 1.0);

		if (clamped_x != mouse_loc.x || clamped_y != mouse_loc.y)
			CGWarpMouseCursorPosition(CGPointMake(clamped_x, get_primary_screen_height_pt() - clamped_y));
	}

	const i16 dx = static_cast<i16>(std::round([event deltaX]));
	const i16 dy = static_cast<i16>(std::round([event deltaY]));

	if (dx != 0 || dy != 0)
		runtime->push_event({.value = {dx, dy}, .type = brc::window_event_type_e::delta});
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
	brc::window_runtime_t* runtime = ((BrcWindow*)self.window).brcRuntime;

	if (runtime == nullptr)
		return;

	runtime->mouse_position = [self mousePositionFromEvent:event];

	const double   dx	 = [event scrollingDeltaX];
	const double   dy	 = [event scrollingDeltaY];
	brc::vec2i16_t steps = brc::vec2i16_t::zero;

	if ([event hasPreciseScrollingDeltas])
	{
		_scrollAccumX += dx / 10.0;
		_scrollAccumY += dy / 10.0;
		steps = {static_cast<i16>(std::trunc(_scrollAccumX)), static_cast<i16>(std::trunc(_scrollAccumY))};
		_scrollAccumX -= steps.x;
		_scrollAccumY -= steps.y;
	}
	else
	{
		steps = {static_cast<i16>(std::round(dx)), static_cast<i16>(std::round(dy))};
	}

	if (steps != brc::vec2i16_t::zero)
		runtime->push_event({.value = steps, .type = brc::window_event_type_e::wheel, .wheel_delta = static_cast<f32>(steps.y)});
}

- (void)keyDown:(NSEvent*)event
{
	brc::window_runtime_t* runtime = ((BrcWindow*)self.window).brcRuntime;

	if (runtime == nullptr)
		return;

	const auto action = [event isARepeat] ? brc::window_event_sub_type_e::repeat : brc::window_event_sub_type_e::press;
	runtime->push_event({.button = [event keyCode], .type = brc::window_event_type_e::key, .sub_type = action});
}

- (void)keyUp:(NSEvent*)event
{
	brc::window_runtime_t* runtime = ((BrcWindow*)self.window).brcRuntime;

	if (runtime == nullptr)
		return;

	runtime->push_event({.button = [event keyCode], .type = brc::window_event_type_e::key, .sub_type = brc::window_event_sub_type_e::release});
}

- (void)flagsChanged:(NSEvent*)event
{
	brc::window_runtime_t* runtime = ((BrcWindow*)self.window).brcRuntime;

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

	runtime->push_event({.button = code, .type = brc::window_event_type_e::key, .sub_type = down ? brc::window_event_sub_type_e::press : brc::window_event_sub_type_e::release});
}

@end

@interface BrcWindowDelegate : NSObject <NSWindowDelegate>
@end

@implementation BrcWindowDelegate

- (void)syncPosition:(BrcWindow*)window
{
	brc::window_runtime_t* runtime = window.brcRuntime;

	if (runtime == nullptr)
		return;

	const NSRect frame = window.frame;
	runtime->pos	   = screen_pt_to_top_left_px(NSMakePoint(NSMinX(frame), NSMaxY(frame)));
	runtime->push_event({.value = runtime->pos, .type = brc::window_event_type_e::repos});
}

- (void)syncSize:(BrcWindow*)window
{
	brc::window_runtime_t* runtime = window.brcRuntime;

	if (runtime == nullptr)
		return;

	const CGFloat		 scale		= get_window_scale(window);
	const NSSize		 content	= window.contentView.bounds.size;
	const brc::vec2u16_t size		= {static_cast<u16>(std::round(content.width * scale)), static_cast<u16>(std::round(content.height * scale))};
	const bool			 fullscreen = (window.styleMask & NSWindowStyleMaskFullScreen) != 0;
	runtime->update_size(size, [window isMiniaturized] != NO, !fullscreen && window.brcMaximized, fullscreen);
}

- (BOOL)windowShouldClose:(NSWindow*)sender
{
	brc::window_runtime_t* runtime = ((BrcWindow*)sender).brcRuntime;

	if (runtime != nullptr)
		runtime->set_flag(brc::window_runtime_flags_e::close_requested);

	return NO;
}

- (void)windowDidResize:(NSNotification*)notification
{
	[self syncSize:notification.object];
}

- (void)windowDidMove:(NSNotification*)notification
{
	[self syncPosition:notification.object];
}

- (void)windowDidMiniaturize:(NSNotification*)notification
{
	[self syncSize:notification.object];
}

- (void)windowDidDeminiaturize:(NSNotification*)notification
{
	[self syncSize:notification.object];
}

- (void)windowDidEnterFullScreen:(NSNotification*)notification
{
	BrcWindow* window			  = notification.object;
	window.brcFullscreenRequested = NO;
	window.brcMaximized			  = NO;
	[self syncPosition:window];
	[self syncSize:window];
}

- (void)restoreWindowStyle:(BrcWindow*)window
{
	window.brcFullscreenRequested = NO;

	if (window.brcRestoreStyleOnExitFullscreen)
	{
		window.brcRestoreStyleOnExitFullscreen = NO;
		[window setStyleMask:window.brcRestoreStyleMask];
	}
}

- (void)windowDidExitFullScreen:(NSNotification*)notification
{
	BrcWindow* window = notification.object;
	[self restoreWindowStyle:window];
	[self syncPosition:window];
	[self syncSize:window];
}

- (void)windowDidFailToEnterFullScreen:(NSWindow*)window
{
	[self restoreWindowStyle:(BrcWindow*)window];
}

- (void)windowDidFailToExitFullScreen:(NSWindow*)window
{
	((BrcWindow*)window).brcFullscreenRequested = NO;
}

- (void)windowDidBecomeKey:(NSNotification*)notification
{
	BrcWindow*			   window  = notification.object;
	brc::window_runtime_t* runtime = window.brcRuntime;

	if (runtime == nullptr)
		return;

	runtime->set_flag(brc::window_runtime_flags_e::has_focus);
	apply_cursor_confinement(window, runtime->cursor_confinement, runtime->cursor_confinement_position);
	apply_cursor_visibility(runtime->cursor_visible);
	runtime->push_event({.type = brc::window_event_type_e::focus, .sub_type = brc::window_event_sub_type_e::press});
}

- (void)windowDidResignKey:(NSNotification*)notification
{
	BrcWindow*			   window  = notification.object;
	brc::window_runtime_t* runtime = window.brcRuntime;

	if (runtime == nullptr)
		return;

	runtime->remove_flag(brc::window_runtime_flags_e::has_focus);
	release_cursor_confinement();
	apply_cursor_visibility(true);
	runtime->push_event({.type = brc::window_event_type_e::focus, .sub_type = brc::window_event_sub_type_e::release});
}

- (void)syncDisplay:(BrcWindow*)window
{
	brc::window_runtime_t* runtime = window.brcRuntime;

	if (runtime == nullptr)
		return;

	runtime->monitor_info				   = fetch_monitor_info(window.screen ?: NSScreen.mainScreen);
	window.contentView.layer.contentsScale = get_window_scale(window);
	[self syncSize:window];
	runtime->push_event({.type = brc::window_event_type_e::display_change});
}

- (void)windowDidChangeBackingProperties:(NSNotification*)notification
{
	[self syncDisplay:notification.object];
}

- (void)windowDidChangeScreen:(NSNotification*)notification
{
	[self syncPosition:notification.object];
	[self syncDisplay:notification.object];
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

	void process_t::get_all_monitors(vector_t<monitor_info_t>& out)
	{
		@autoreleasepool
		{
			for (NSScreen* screen in [NSScreen screens])
				out.push_back(fetch_monitor_info(screen));
		}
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

	bool process_t::is_key_down(input_code_e key)
	{
		const u16 code = static_cast<u16>(key);

		if (code >= BRC_MOUSE_0 && code <= BRC_MOUSE_LAST)
			return is_mouse_down(key);

		if (code >= 128u)
			return false;

		return CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, static_cast<CGKeyCode>(code));
	}

	bool process_t::is_mouse_down(input_code_e button)
	{
		const u16 code = static_cast<u16>(button);

		if (code < BRC_MOUSE_0 || code > BRC_MOUSE_LAST)
			return false;

		const u16		 idx  = code - BRC_MOUSE_0;
		const NSUInteger mask = [NSEvent pressedMouseButtons];
		return (mask & (1ull << idx)) != 0;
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
			NSWindow* window = (__bridge NSWindow*)window_handle;
			CGWarpMouseCursorPosition(client_px_to_cg_pt(window, position));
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

			BrcWindow* window = [[BrcWindow alloc] initWithContentRect:rect styleMask:get_style_mask(window_style) backing:NSBackingStoreBuffered defer:NO];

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

			if (window.brcIsAlpha)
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
			[view setWantsLayer:YES];
			[window setContentView:view];

			window.brcDelegate = [[BrcWindowDelegate alloc] init];
			[window setDelegate:window.brcDelegate];

			const CGFloat win_scale	  = get_window_scale(window);
			CAMetalLayer* metal_layer = (CAMetalLayer*)view.layer;
			metal_layer.contentsScale = win_scale;

			runtime.window_handle	= (__bridge_retained void*)window;
			runtime.platform_handle = (__bridge void*)metal_layer;
			runtime.monitor_info	= fetch_monitor_info(window.screen ?: NSScreen.mainScreen);
			runtime.pos				= pos;
			runtime.size			= {static_cast<u16>(std::round(pt_w * win_scale)), static_cast<u16>(std::round(pt_h * win_scale))};
			runtime.style			= window_style;
			runtime.is_hidden		= false;

			if (window.brcIsAlpha)
				[window orderFront:nil];
			else
				[window makeKeyAndOrderFront:nil];

			return true;
		}
	}

	void process_t::destroy_window(void* window_handle)
	{
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			BrcWindow* window = (__bridge_transfer BrcWindow*)window_handle;

			if (g_cursor_state.confined_window == window)
				release_cursor_confinement();

			if (window.brcRuntime->has_flag(window_runtime_flags_e::has_focus))
				apply_cursor_visibility(true);

			window.brcRuntime = nullptr;
			[window setDelegate:nil];
			window.brcDelegate = nil;
			[window orderOut:nil];
			[window close];
		}
	}

	void process_t::set_window_size(void* window_handle, const vec2u16_t& size, window_style_e style)
	{
		BRC_ASSERT(window_handle != nullptr);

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
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			NSWindow*	  window = (__bridge NSWindow*)window_handle;
			const NSPoint top_pt = top_left_px_to_screen_pt(pos);
			[window setFrameTopLeftPoint:top_pt];
		}
	}

	void process_t::set_window_visible(void* window_handle, bool visible)
	{
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;

			window.brcRuntime->is_hidden = !visible;

			if (visible)
				[window orderFront:nil];
			else
				[window orderOut:nil];
		}
	}

	void process_t::set_window_style(void* window_handle, const vec2u16_t& size, window_style_e style)
	{
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			BrcWindow* window		 = (__bridge BrcWindow*)window_handle;
			window.brcIsAlpha		 = style == window_style_e::alpha;
			window.brcRuntime->style = style;
			[window setStyleMask:get_style_mask(style)];

			[window setHasShadow:!window.brcIsAlpha];
			[window setOpaque:!window.brcIsAlpha];
			[window setBackgroundColor:window.brcIsAlpha ? NSColor.clearColor : NSColor.windowBackgroundColor];
			[window setAlphaValue:window.brcIsAlpha ? 0.5 : 1.0];
			[window setIgnoresMouseEvents:window.brcIsAlpha];
			[window setLevel:window.brcIsAlpha ? NSFloatingWindowLevel : NSNormalWindowLevel];

			set_window_size(window_handle, size, style);
		}
	}

	void process_t::minimize_window(void* window_handle)
	{
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			NSWindow* window = (__bridge NSWindow*)window_handle;
			[window miniaturize:nil];
		}
	}

	void process_t::toggle_maximize_window(void* window_handle)
	{
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;
			set_window_maximized(window_handle, !window.brcMaximized);
		}
	}

	void process_t::set_window_maximized(void* window_handle, bool maximized)
	{
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			BrcWindow* window = (__bridge BrcWindow*)window_handle;

			if (([window styleMask] & NSWindowStyleMaskFullScreen) != 0)
				return;

			if (window.brcMaximized == maximized)
				return;

			if (maximized)
			{
				window.brcRestoreFrame = [window frame];
				window.brcMaximized	   = YES;
				NSScreen* screen	   = window.screen ?: NSScreen.mainScreen;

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
		BRC_ASSERT(window_handle != nullptr);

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
					[window setStyleMask:get_style_mask(window_style_e::app_window)];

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
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			NSWindow* window = (__bridge NSWindow*)window_handle;
			[NSApp activateIgnoringOtherApps:YES];
			[window makeKeyAndOrderFront:nil];
		}
	}

	void process_t::set_cursor_confinement(void* window_handle, window_cursor_confinement_e conf)
	{
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			BrcWindow*		  window  = (__bridge BrcWindow*)window_handle;
			window_runtime_t& runtime = *window.brcRuntime;

			if (runtime.update_cursor_confinement(conf, runtime.cursor_confinement_position))
				apply_cursor_confinement(window, conf, runtime.cursor_confinement_position);
		}
	}

	void process_t::set_cursor_confinement_position(void* window_handle, const vec2i16_t& position)
	{
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			BrcWindow*		  window  = (__bridge BrcWindow*)window_handle;
			window_runtime_t& runtime = *window.brcRuntime;

			if (runtime.update_cursor_confinement(window_cursor_confinement_e::position, position))
				apply_cursor_confinement(window, runtime.cursor_confinement, position);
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
		BRC_ASSERT(window_handle != nullptr);

		@autoreleasepool
		{
			BrcWindow*		  window  = (__bridge BrcWindow*)window_handle;
			window_runtime_t& runtime = *window.brcRuntime;
			runtime.cursor_visible	  = visible;

			if (runtime.has_flag(window_runtime_flags_e::has_focus))
				apply_cursor_visibility(visible);
		}
	}
}
