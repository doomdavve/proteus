#include "wake_velocity/wake_console_bridge.h"
#include "wake_velocity/wake_window.h"

#include <stdio.h>

void wake_console_bridge_clipboard(
    WakeConsole *console, const HostInput *input, bool shortcut, bool shift)
{
    if (shortcut && host_input_key_pressed(input, HOST_KEY_C)) {
        static char text[WAKE_CONSOLE_TRANSCRIPT];
        if (wake_console_transcript(console, shift, text, sizeof(text))) {
            wake_window_clipboard_set(text);
            snprintf(console->notice, sizeof(console->notice), "Copied %s",
                shift ? "scrollback" : "latest output");
        } else
            snprintf(console->notice, sizeof(console->notice), "Nothing to copy yet");
    }
    if (shortcut && host_input_key_pressed(input, HOST_KEY_V)) {
        char text[WAKE_CONSOLE_INPUT + 1]; // Room for one too many, which the paste refuses.
        if (wake_window_clipboard_get(text, sizeof(text)))
            wake_console_paste(console, text);
    }
}
