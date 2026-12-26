#include "stdafx.h"
#include "macos_display_mode.h"

#ifdef __APPLE__
#include <QScreen>
#include <QWindow>

#include <CoreGraphics/CoreGraphics.h>

LOG_CHANNEL(gui_log, "GUI");

namespace macos_display_mode
{
	// kDisplayModeNativeFlag from IOKit/graphics/IOGraphicsTypes.h
	static constexpr u32 native_flag = 0x02000000;

	static bool s_changed = false;

	void enter_native(const QWindow* window)
	{
		if (s_changed || !window || !window->screen())
		{
			return;
		}

		const QPoint center = window->screen()->geometry().center();
		CGDirectDisplayID display = 0;
		u32 count = 0;

		if (CGGetDisplaysWithPoint(CGPointMake(center.x(), center.y()), 1, &display, &count) != kCGErrorSuccess || count == 0)
		{
			return;
		}

		if (CGDisplayIsBuiltin(display))
		{
			return;
		}

		CGDisplayModeRef current = CGDisplayCopyDisplayMode(display);

		if (!current)
		{
			return;
		}

		const usz cur_pw = CGDisplayModeGetPixelWidth(current);
		const usz cur_ph = CGDisplayModeGetPixelHeight(current);
		const double cur_hz = CGDisplayModeGetRefreshRate(current);
		CGDisplayModeRelease(current);

		const void* keys[] = { kCGDisplayShowDuplicateLowResolutionModes };
		const void* values[] = { kCFBooleanTrue };
		CFDictionaryRef options = CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFArrayRef modes = CGDisplayCopyAllDisplayModes(display, options);
		CFRelease(options);

		if (!modes)
		{
			return;
		}

		// Prefer the current refresh rate, then HiDPI
		CGDisplayModeRef best = nullptr;
		int best_score = 0;

		for (CFIndex i = 0; i < CFArrayGetCount(modes); i++)
		{
			const auto mode = static_cast<CGDisplayModeRef>(const_cast<void*>(CFArrayGetValueAtIndex(modes, i)));

			if (!(CGDisplayModeGetIOFlags(mode) & native_flag) || !CGDisplayModeIsUsableForDesktopGUI(mode))
			{
				continue;
			}

			const bool hidpi = CGDisplayModeGetPixelWidth(mode) == CGDisplayModeGetWidth(mode) * 2;
			const bool same_hz = CGDisplayModeGetRefreshRate(mode) == cur_hz;
			const int score = 1 + (same_hz ? 2 : 0) + (hidpi ? 1 : 0);

			if (score > best_score)
			{
				best = mode;
				best_score = score;
			}
		}

		if (best && (CGDisplayModeGetPixelWidth(best) != cur_pw || CGDisplayModeGetPixelHeight(best) != cur_ph))
		{
			CGDisplayConfigRef config = nullptr;

			if (CGBeginDisplayConfiguration(&config) == kCGErrorSuccess)
			{
				CGConfigureDisplayWithDisplayMode(config, display, best, nullptr);
				const CGError err = CGCompleteDisplayConfiguration(config, kCGConfigureForAppOnly);

				gui_log.notice("Fullscreen: display %u from %ux%u px to native %ux%u px (%ux%u pt) @%u Hz: %s", display, cur_pw, cur_ph,
					CGDisplayModeGetPixelWidth(best), CGDisplayModeGetPixelHeight(best), CGDisplayModeGetWidth(best), CGDisplayModeGetHeight(best),
					static_cast<u32>(CGDisplayModeGetRefreshRate(best)), err == kCGErrorSuccess ? "ok" : "failed");

				s_changed = err == kCGErrorSuccess;
			}
		}

		CFRelease(modes);
	}

	void restore()
	{
		if (!s_changed)
		{
			return;
		}

		s_changed = false;
		CGRestorePermanentDisplayConfiguration();
		gui_log.notice("Fullscreen: restored the user's display configuration");
	}
}
#else
namespace macos_display_mode
{
	void enter_native(const QWindow*) {}
	void restore() {}
}
#endif
