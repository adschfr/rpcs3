#pragma once

class QWindow;

namespace macos_display_mode
{
	// Switches the external display of the window to its native pixel size. No-op on other platforms.
	void enter_native(const QWindow* window);

	// Restores the previous display configuration
	void restore();
}
