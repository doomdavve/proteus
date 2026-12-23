#ifndef WAKE_CONSOLE_BRIDGE_H
#define WAKE_CONSOLE_BRIDGE_H
// What the live console needs from its platform: the clipboard shortcuts and the Tab key. The
// functions marked unused served the browser page, which RE5.2 removed.

#include "wake_velocity/wake_console.h"
#include <stdbool.h>

// Unused: does nothing.
void wake_console_bridge_sync(const WakeConsole *console);
// Unused: does nothing.
void wake_console_bridge_closed(void);
// Once per open frame, before typed text: copies (Ctrl/Cmd+C, Shift for the scrollback)
// and pastes (Ctrl/Cmd+V) through the window's clipboard.
void wake_console_bridge_clipboard(
    WakeConsole *console, const HostInput *input, bool shortcut, bool shift);
// Unused: does nothing.
void wake_console_bridge_complete(WakeConsole *console);
// Whether a Tab press in the frame's key queue completes. Always true.
bool wake_console_bridge_tab_key(void);
// Whether the console has a text-entry affordance. Always true.
bool wake_console_bridge_text_entry(void);
// Unused: does nothing.
void wake_console_bridge_state(bool open, bool available, bool focused);
#endif
