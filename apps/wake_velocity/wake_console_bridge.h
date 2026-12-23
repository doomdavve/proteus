#ifndef WAKE_CONSOLE_BRIDGE_H
#define WAKE_CONSOLE_BRIDGE_H

#include "wake_velocity/wake_console.h"
#include <stdbool.h>

// The live console's clipboard shortcuts, once per open frame before typed text: copies
// (Ctrl/Cmd+C, Shift for the scrollback) and pastes (Ctrl/Cmd+V) through the window's clipboard.
void wake_console_bridge_clipboard(
    WakeConsole *console, const HostInput *input, bool shortcut, bool shift);
#endif
