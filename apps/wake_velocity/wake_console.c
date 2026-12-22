#include "wake_velocity/wake_console.h"

#include "raylib.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_ui_canvas_rl.h"
#include "wake_velocity/wake_command.h"
#include "wake_velocity/wake_console_bridge.h"
#include <limits.h>

#include <stdio.h>
#include <string.h>

// Use the small face's natural advances for prose; only the ASCII drawing uses six-pixel cells.
// Nine-pixel rows leave room for descenders and a visible block cursor.
enum { LOGO_CELL = 6, LINE_HEIGHT = 9, PAD = 4 };

static const BoatUiFonts *console_fonts; // NULL measures with raylib's.

void wake_console_use_fonts(const BoatUiFonts *fonts) { console_fonts = fonts; }

// Only for measuring: it draws nothing with fonts of its own.
static BoatUiCanvas measuring_canvas(void)
{
    return console_fonts ? (BoatUiCanvas) { .fonts = console_fonts }
                         : boat_ui_canvas_rl_current(0, 0);
}

static int glyph_width_canvas(const BoatUiCanvas *canvas, char c)
{
    char glyph[] = { c, 0 };
    return c == ' ' ? 3 : boat_ui_canvas_compact_width(canvas, glyph);
}

static int text_width_canvas(const BoatUiCanvas *canvas, const char *text, size_t count)
{
    int width = 0;
    for (size_t i = 0; i < count && text[i]; ++i)
        width += glyph_width_canvas(canvas, text[i]);
    return width;
}

static size_t fit_text_canvas(
    const BoatUiCanvas *canvas, const char *text, int width, bool monospace)
{
    size_t count = 0;
    while (text[count]) {
        int advance = monospace ? LOGO_CELL : glyph_width_canvas(canvas, text[count]);
        if (advance > width)
            break;
        width -= advance;
        ++count;
    }
    return count;
}

static size_t wrap_text_canvas(
    const BoatUiCanvas *canvas, const char *text, int width, bool monospace)
{
    size_t count = fit_text_canvas(canvas, text, width, monospace);
    if (!monospace && text[count])
        for (size_t i = count; i > 0; --i)
            if (text[i - 1] == ' ')
                return i;
    return count ? count : 1;
}

static unsigned wrapped_rows_canvas(
    const BoatUiCanvas *canvas, const WakeConsole *console, int width)
{
    unsigned rows = 0;
    for (unsigned i = 0; i < console->scroll_count; ++i) {
        const char *text = console->scroll[i];
        do {
            size_t count = *text ? wrap_text_canvas(canvas, text, width, console->monospace[i]) : 0;
            ++rows;
            text += count;
        } while (*text);
    }
    return rows;
}

static size_t wrap_text(const char *text, int width, bool monospace)
{
    BoatUiCanvas canvas = measuring_canvas();
    return wrap_text_canvas(&canvas, text, width, monospace);
}

static unsigned wrapped_rows(const WakeConsole *console, int width)
{
    BoatUiCanvas canvas = measuring_canvas();
    return wrapped_rows_canvas(&canvas, console, width);
}

size_t wake_console_transcript(const WakeConsole *console, bool all, char *out, size_t capacity)
{
    if (!capacity)
        return 0;
    size_t at = 0;
    for (unsigned i = all ? 0 : console->output_start; i < console->scroll_count; ++i) {
        size_t length = strlen(console->scroll[i]);
        if (length + 1 >= capacity - at)
            break; // Never copy a partial logical line.
        memcpy(out + at, console->scroll[i], length);
        at += length;
        out[at++] = '\n';
    }
    out[at] = 0;
    return at;
}

static void sync_browser(const WakeConsole *console) { wake_console_bridge_sync(console); }

void wake_console_init(WakeConsole *console)
{
    memset(console, 0, sizeof(*console));
    console->history_at = -1;
    console->text_width = 312;
    console->visible_rows = 15;
}

void wake_console_open(WakeConsole *console, const char *version)
{
    console->open = true;
    if (console->welcomed)
        return;
    console->welcomed = true;
    wake_console_print(console, "             v  ~.     v");
    wake_console_print(console, "    v           /|");
    wake_console_print(console, "               / |       v");
    wake_console_print(console, "        v     /__|__");
    wake_console_print(console, "            \\--------/");
    wake_console_print(console, "~~~~~~~~~~~~~`~~~~~~'~~~~~~~~~~~~~~~~~~");
    for (unsigned i = console->scroll_count - 6; i < console->scroll_count; ++i)
        console->monospace[i] = true;
    char title[WAKE_CONSOLE_LINE];
    snprintf(title, sizeof(title), "Wake Velocity %s", version);
    wake_console_print(console, title);
    wake_console_print(console, "/help: commands   /status: session");
    wake_console_print(console, "Lua: edit def   = expression: inspect");
    wake_console_print(console, "The world keeps running. Helm neutral.");
    wake_console_print(console, "Ctrl/Cmd+C copy; +Shift: all output");
    wake_console_print(console, "Ctrl/Cmd+V paste  Up/Down history");
}

bool wake_console_open_pressed(const HostInput *input)
{
    return host_input_key_pressed(input, HOST_KEY_GRAVE)
        || host_input_key_pressed(input, HOST_KEY_ISO)
        || host_input_key_pressed(input, HOST_KEY_F2);
}

void wake_console_print(void *context, const char *line)
{
    WakeConsole *console = context;
    if (!console || !line)
        return;
    if (console->scroll_count == WAKE_CONSOLE_SCROLL) {
        memmove(console->scroll, console->scroll + 1,
            (WAKE_CONSOLE_SCROLL - 1) * sizeof(console->scroll[0]));
        memmove(console->monospace, console->monospace + 1,
            (WAKE_CONSOLE_SCROLL - 1) * sizeof(console->monospace[0]));
        --console->scroll_count;
        if (console->output_start)
            --console->output_start;
    }
    // Keep one printable ASCII line. The bitmap font and editor have the same character set.
    console->monospace[console->scroll_count] = false;
    size_t at = 0;
    for (; *line && at < WAKE_CONSOLE_LINE - 1; ++line)
        console->scroll[console->scroll_count][at++] = *line >= 32 && *line < 127 ? *line : ' ';
    console->scroll[console->scroll_count++][at] = 0;
    if (console->scroll_back) {
        unsigned rows = wrapped_rows(console, (int)console->text_width);
        const char *text = console->scroll[console->scroll_count - 1];
        unsigned added = 0;
        do {
            size_t count = *text ? wrap_text(text, (int)console->text_width, false) : 0;
            ++added;
            text += count;
        } while (*text);
        console->scroll_back += added;
        unsigned maximum = rows > console->visible_rows ? rows - console->visible_rows : 0;
        if (console->scroll_back > maximum)
            console->scroll_back = maximum;
    }
    sync_browser(console);
}

void wake_console_clear(void *context)
{
    WakeConsole *console = context;
    if (!console)
        return;
    console->scroll_count = console->scroll_back = console->output_start = 0;
    sync_browser(console);
}

void wake_console_begin_command(WakeConsole *console, const char *line)
{
    console->scroll_back = 0;
    console->notice[0] = 0;
    // Echo in bounded chunks so even a full 479-byte command remains available to Copy.
    unsigned start = console->scroll_count;
    do {
        char echo[WAKE_CONSOLE_LINE];
        size_t length = strlen(line);
        if (length > sizeof(echo) - 3)
            length = sizeof(echo) - 3;
        snprintf(echo, sizeof(echo), "> %.*s", (int)length, line);
        bool full = console->scroll_count == WAKE_CONSOLE_SCROLL;
        wake_console_print(console, echo);
        if (full && start)
            --start;
        line += length;
    } while (*line);
    console->output_start = start;
    sync_browser(console);
}

static void changed(WakeConsole *console)
{
    console->history_at = -1;
    console->completing = false;
    console->notice[0] = 0;
}

bool wake_console_paste(WakeConsole *console, const char *text)
{
    if (!text)
        return false;
    size_t length = strlen(text);
    if (length >= sizeof(console->input) - console->length) {
        snprintf(console->notice, sizeof(console->notice), "Paste too long (max %d)",
            WAKE_CONSOLE_INPUT - 1);
        return false;
    }
    for (size_t i = 0; i < length; ++i)
        if ((unsigned char)text[i] < 32 || (unsigned char)text[i] >= 127) {
            snprintf(
                console->notice, sizeof(console->notice), "Paste one ASCII line; Enter runs it");
            return false;
        }
    memmove(console->input + console->cursor + length, console->input + console->cursor,
        console->length - console->cursor + 1);
    memcpy(console->input + console->cursor, text, length);
    console->cursor += length;
    console->length += length;
    changed(console);
    return true;
}

bool wake_console_complete(WakeConsole *console, bool reverse)
{
    if (!console->open)
        return false;
    size_t start = 0;
    while (console->input[start] == ' ')
        ++start;
    if (console->input[start] != '/' || console->cursor <= start)
        return false;
    size_t end = start + 1;
    while (console->input[end] && console->input[end] != ' ')
        ++end;
    if (console->cursor > end)
        return false; // Lua and command arguments belong to the user.
    char prefix[WAKE_CONSOLE_INPUT];
    if (console->completing)
        snprintf(prefix, sizeof(prefix), "%s", console->completion_prefix);
    else {
        size_t length = console->cursor - start - 1;
        memcpy(prefix, console->input + start + 1, length);
        prefix[length] = 0;
    }
    const char *matches[16];
    unsigned count = wake_command_completions(prefix, matches, 16);
    if (!count) {
        snprintf(console->notice, sizeof(console->notice), "No command matches /%.35s", prefix);
        return false;
    }
    unsigned index = reverse ? count - 1 : 0;
    size_t length = strlen(matches[index]);
    if (console->completing) {
        if (console->completion_index != UINT_MAX)
            index = reverse ? (console->completion_index + count - 1) % count
                            : (console->completion_index + 1) % count;
        length = strlen(matches[index]);
    } else if (!reverse && count > 1) {
        size_t common = strlen(matches[0]);
        for (unsigned i = 1; i < count; ++i) {
            size_t j = 0;
            while (j < common && matches[0][j] == matches[i][j])
                ++j;
            common = j;
        }
        if (common > strlen(prefix)) {
            length = common;
            index = UINT_MAX; // The next Tab starts cycling full matches.
        }
    }
    size_t old_length = end - start - 1;
    size_t next_length = console->length - old_length + length;
    if (next_length >= sizeof(console->input)) {
        snprintf(console->notice, sizeof(console->notice), "Completion does not fit");
        return false;
    }
    memmove(console->input + start + 1 + length, console->input + end, console->length - end + 1);
    memcpy(console->input + start + 1, matches[index == UINT_MAX ? 0 : index], length);
    console->length = next_length;
    console->cursor = start + 1 + length;
    changed(console);
    console->completing = true;
    console->completion_index = index;
    snprintf(console->completion_prefix, sizeof(console->completion_prefix), "%s", prefix);
    if (count > 1)
        snprintf(console->notice, sizeof(console->notice), "%u matches; Tab next / Shift+Tab back",
            count);
    return true;
}

static void recall(WakeConsole *console, bool older)
{
    if (!console->history_count)
        return;
    if (older) {
        if (console->history_at < 0) {
            snprintf(console->draft, sizeof(console->draft), "%s", console->input);
            console->history_at = (int)console->history_count - 1;
        } else if (console->history_at > 0)
            --console->history_at;
    } else {
        if (console->history_at < 0)
            return;
        if (++console->history_at >= (int)console->history_count)
            console->history_at = -1;
    }
    snprintf(console->input, sizeof(console->input), "%s",
        console->history_at < 0 ? console->draft : console->history[console->history_at]);
    console->cursor = console->length = strlen(console->input);
}

bool wake_console_input(
    WakeConsole *console, HostKey key, int character, char *out, size_t capacity)
{
    if (!console->open || !out || !capacity)
        return false;
    if (key == HOST_KEY_TAB) {
        wake_console_complete(console, false);
        return false;
    }
    if (key)
        console->completing = false;
    if (key == HOST_KEY_ESCAPE) {
        console->open = false;
        return false;
    }
    if (key == HOST_KEY_ENTER || key == HOST_KEY_KP_ENTER) {
        if (console->length >= capacity)
            return false;
        memcpy(out, console->input, console->length + 1);
        bool submitted = console->length > 0;
        if (submitted
            && (!console->history_count
                || strcmp(console->history[console->history_count - 1], console->input))) {
            if (console->history_count == WAKE_CONSOLE_HISTORY) {
                memmove(console->history, console->history + 1,
                    (WAKE_CONSOLE_HISTORY - 1) * sizeof(console->history[0]));
                --console->history_count;
            }
            snprintf(console->history[console->history_count++], WAKE_CONSOLE_INPUT, "%s",
                console->input);
        }
        console->input[0] = console->draft[0] = 0;
        console->length = console->cursor = 0;
        console->history_at = -1;
        return submitted;
    }
    if (key == HOST_KEY_LEFT && console->cursor)
        --console->cursor;
    else if (key == HOST_KEY_RIGHT && console->cursor < console->length)
        ++console->cursor;
    else if (key == HOST_KEY_HOME)
        console->cursor = 0;
    else if (key == HOST_KEY_END)
        console->cursor = console->length;
    else if ((key == HOST_KEY_BACKSPACE && console->cursor)
        || (key == HOST_KEY_DELETE && console->cursor < console->length)) {
        size_t at = key == HOST_KEY_BACKSPACE ? --console->cursor : console->cursor;
        memmove(console->input + at, console->input + at + 1, console->length - at);
        --console->length;
        changed(console);
    } else if (key == HOST_KEY_UP || key == HOST_KEY_DOWN)
        recall(console, key == HOST_KEY_UP);
    else if (key == HOST_KEY_PAGE_UP || key == HOST_KEY_PAGE_DOWN) {
        unsigned rows = wrapped_rows(console, (int)console->text_width);
        unsigned maximum = rows > console->visible_rows ? rows - console->visible_rows : 0;
        unsigned step = console->visible_rows > 1 ? console->visible_rows - 1 : 1;
        if (key == HOST_KEY_PAGE_UP) {
            console->scroll_back += step;
            if (console->scroll_back > maximum)
                console->scroll_back = maximum;
        } else
            console->scroll_back = console->scroll_back > step ? console->scroll_back - step : 0;
    }
    if (character >= 32 && character < 127) {
        char text[] = { (char)character, 0 };
        wake_console_paste(console, text);
    }
    return false;
}

static WakeConsoleView console_view_canvas(
    const BoatUiCanvas *canvas, const WakeConsole *console, int width, int height)
{
    WakeConsoleView view = { 0 };
    if (width < 64 || height < 64)
        return view;
    view.text_width = width - PAD * 2;
    view.panel = height * 7 / 8;
    view.rows = (view.panel - PAD * 2) / LINE_HEIGHT - 3;
    if (view.rows < 1)
        view.rows = 1;
    view.panel = PAD * 2 + (view.rows + 3) * LINE_HEIGHT;
    view.cursor_width = console->cursor < console->length
        ? glyph_width_canvas(canvas, console->input[console->cursor])
        : glyph_width_canvas(canvas, '0');
    int available = view.text_width - text_width_canvas(canvas, "> ", 2);
    int before_cursor = text_width_canvas(canvas, console->input, console->cursor);
    while (before_cursor + view.cursor_width > available)
        before_cursor -= glyph_width_canvas(canvas, console->input[view.input_first++]);
    view.input_count = fit_text_canvas(canvas, console->input + view.input_first, available, false);
    view.cursor_x = PAD + text_width_canvas(canvas, "> ", 2) + before_cursor;

    return view;
}

WakeConsoleView wake_console_view(const WakeConsole *console, int width, int height)
{
    BoatUiCanvas canvas = measuring_canvas();
    return console_view_canvas(&canvas, console, width, height);
}

bool wake_console_update(
    WakeConsole *console, HostInput *input, int width, int height, char *out, size_t capacity)
{
    WakeConsoleView view = wake_console_view(console, width, height);
    unsigned width_pixels = view.text_width > 0 ? (unsigned)view.text_width : 1;
    if (width_pixels != console->text_width)
        console->scroll_back = 0;
    console->text_width = width_pixels;
    console->visible_rows = view.rows > 0 ? (unsigned)view.rows : 1;
    bool shift = host_input_key_down(input, HOST_KEY_LEFT_SHIFT)
        || host_input_key_down(input, HOST_KEY_RIGHT_SHIFT);
    bool shortcut = (host_input_key_down(input, HOST_KEY_LEFT_CONTROL)
                        || host_input_key_down(input, HOST_KEY_RIGHT_CONTROL)
                        || host_input_key_down(input, HOST_KEY_LEFT_SUPER)
                        || host_input_key_down(input, HOST_KEY_RIGHT_SUPER))
        && !host_input_key_down(input, HOST_KEY_LEFT_ALT)
        && !host_input_key_down(input, HOST_KEY_RIGHT_ALT);
    if (host_input_key_pressed(input, HOST_KEY_ESCAPE) || host_input_key_pressed(input, HOST_KEY_F2)
        || (!shift
            && (host_input_key_pressed(input, HOST_KEY_GRAVE)
                || host_input_key_pressed(input, HOST_KEY_ISO)))) {
        console->open = false;
        wake_console_bridge_closed();
        while (host_input_next_text(input)) { }
        return false;
    }
    wake_console_bridge_clipboard(console, input, shortcut, shift);
    uint32_t character;
    while ((character = host_input_next_text(input)))
        if (!shortcut)
            wake_console_input(console, HOST_KEY_NONE, (int)character, out, capacity);
    wake_console_bridge_complete(console);
    const HostKey keys[] = { HOST_KEY_ENTER, HOST_KEY_KP_ENTER, HOST_KEY_BACKSPACE, HOST_KEY_DELETE,
        HOST_KEY_LEFT, HOST_KEY_RIGHT, HOST_KEY_HOME, HOST_KEY_END, HOST_KEY_UP, HOST_KEY_DOWN,
        HOST_KEY_PAGE_UP, HOST_KEY_PAGE_DOWN };
    // Queued press events preserve quick release/re-presses between frames. Repeats are a
    // separate signal, so a held editing key repeats without submitting Enter again.
    HostKey queued_key;
    while ((queued_key = host_input_next_key(input))) {
        if (queued_key == HOST_KEY_TAB && wake_console_bridge_tab_key())
            wake_console_complete(console, shift);
        for (unsigned i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
            if (queued_key == keys[i]) {
                if (wake_console_input(console, queued_key, 0, out, capacity))
                    return true;
                break;
            }
    }
    for (unsigned i = 2; i < sizeof(keys) / sizeof(keys[0]); ++i)
        if (host_input_key_repeated(input, keys[i]))
            wake_console_input(console, keys[i], 0, out, capacity);
    float wheel = host_input_wheel(input);
    if (wheel != 0)
        wake_console_input(
            console, wheel > 0 ? HOST_KEY_PAGE_UP : HOST_KEY_PAGE_DOWN, 0, out, capacity);
    return false;
}

static void draw_text_canvas(BoatUiCanvas *canvas, const char *text, size_t count, int x, int y,
    bool monospace, BoatColor color)
{
    for (size_t i = 0; i < count && text[i]; ++i) {
        char glyph[] = { text[i], 0 };
        int natural = boat_ui_canvas_compact_width(canvas, glyph);
        int advance = monospace ? LOGO_CELL : glyph_width_canvas(canvas, text[i]);
        int center = x + (monospace ? LOGO_CELL / 2 : natural / 2);
        if (!boat_ui_canvas_compact(canvas, glyph, center, y, color))
            boat_ui_canvas_text(canvas, glyph, x, y, 8, color);
        x += advance;
    }
}

static void draw_label_canvas(
    BoatUiCanvas *canvas, const char *text, int width, int y, BoatColor color)
{
    draw_text_canvas(
        canvas, text, fit_text_canvas(canvas, text, width, false), PAD, y, false, color);
}

static Shader backdrop_shader;
static bool backdrop_attempted;
static int backdrop_texel = -1;

void wake_console_unload(void)
{
    if (backdrop_shader.id)
        UnloadShader(backdrop_shader);
    backdrop_shader = (Shader) { 0 };
    backdrop_attempted = false;
    backdrop_texel = -1;
}

static void draw_backdrop(Texture2D background, int width, int height, int panel)
{
    if (!backdrop_attempted) {
        backdrop_attempted = true;
        // Use the existing low-resolution scene texture: nine taps only under the panel, with
        // no extra render target. Text is drawn afterwards and remains crisp. No asset to ship.
        static const char fragment[] =
#ifdef __EMSCRIPTEN__
            "#version 300 es\nprecision mediump float;\n"
#else
            "#version 330\n"
#endif
            "in vec2 fragTexCoord;\n"
            "uniform sampler2D texture0;\n"
            "uniform vec2 texelSize;\n"
            "out vec4 finalColor;\n"
            "void main() {\n"
            "  vec4 sum = vec4(0.0);\n"
            "  for (int y = -1; y <= 1; ++y) {\n"
            "    for (int x = -1; x <= 1; ++x) {\n"
            "      float weight = float((2 - abs(x)) * (2 - abs(y)));\n"
            "      vec2 uv = clamp(fragTexCoord + vec2(float(x), float(y)) * texelSize * 1.5,\n"
            "                      texelSize * 0.5, vec2(1.0) - texelSize * 0.5);\n"
            "      sum += texture(texture0, uv) * weight;\n"
            "    }\n"
            "  }\n"
            "  finalColor = sum / 16.0;\n"
            "}\n";
        backdrop_shader = LoadShaderFromMemory(NULL, fragment);
        backdrop_texel
            = IsShaderValid(backdrop_shader) ? GetShaderLocation(backdrop_shader, "texelSize") : -1;
    }
    if (backdrop_texel < 0)
        return; // Shader refusal leaves the regular translucent overlay available.
    float texel[] = { 1.0f / width, 1.0f / height };
    SetShaderValue(backdrop_shader, backdrop_texel, texel, SHADER_UNIFORM_VEC2);
    BeginShaderMode(backdrop_shader);
    DrawTexturePro(background, (Rectangle) { 0, height - panel, width, -panel },
        (Rectangle) { 0, 0, width, panel }, (Vector2) { 0 }, 0, WHITE);
    EndShaderMode();
}

void wake_console_draw_canvas(BoatUiCanvas *canvas, const WakeConsole *console, int width,
    int height, const BoatUiTexture *background, bool background_flip_y)
{
    if (!canvas || !console)
        return;
    WakeConsoleView view = console_view_canvas(canvas, console, width, height);
    if (!console->open || !view.text_width)
        return;
    BoatColor accent = { 90, 240, 255, 255 }, ink = { 218, 223, 202, 255 },
              white = { 245, 245, 245, 255 };
    bool clip = canvas->width > 0 && canvas->height > 0;
    if (clip)
        boat_ui_canvas_begin_scissor(canvas, (BoatRect) { 0, 0, (float)width, (float)view.panel });
    if (background && boat_ui_texture_valid(*background)) {
        BoatRect src = {
            0.0f,
            background_flip_y ? (float)(height - view.panel) : 0.0f,
            (float)width,
            background_flip_y ? -(float)view.panel : (float)view.panel,
        };
        BoatRect dst = { 0.0f, 0.0f, (float)width, (float)view.panel };
        boat_ui_canvas_console_blur(canvas, *background, src, dst);
    }
    boat_ui_canvas_fill_rect_i(canvas, 0, 0, width, view.panel, (BoatColor) { 8, 15, 22, 195 });
    boat_ui_canvas_fill_rect_i(canvas, 0, view.panel - 2, width, 2, accent);
    unsigned total = wrapped_rows_canvas(canvas, console, view.text_width);
    unsigned maximum = total > (unsigned)view.rows ? total - (unsigned)view.rows : 0;
    unsigned back = console->scroll_back < maximum ? console->scroll_back : maximum;
    unsigned end = total - back;
    unsigned start = end > (unsigned)view.rows ? end - (unsigned)view.rows : 0;
    draw_label_canvas(
        canvas, back ? "SCROLLBACK  PgDn: latest" : "CONSOLE  /help", view.text_width, PAD, accent);
    unsigned row = 0;
    for (unsigned i = 0; i < console->scroll_count; ++i) {
        const char *text = console->scroll[i];
        do {
            size_t count = *text
                ? wrap_text_canvas(canvas, text, view.text_width, console->monospace[i])
                : 0;
            if (row >= start && row < end)
                draw_text_canvas(canvas, text, count, PAD,
                    PAD + LINE_HEIGHT * (1 + (int)(row - start)), console->monospace[i], ink);
            ++row;
            text += count;
        } while (*text);
    }
    int y = PAD + (view.rows + 1) * LINE_HEIGHT;
    draw_text_canvas(canvas, view.input_first ? "< " : "> ", 2, PAD, y, false, accent);
    draw_text_canvas(canvas, console->input + view.input_first, view.input_count,
        PAD + text_width_canvas(canvas, "> ", 2), y, false, white);
    boat_ui_canvas_fill_rect_i(canvas, view.cursor_x, y - 1, view.cursor_width, 9, accent);
    if (console->cursor < console->length)
        draw_text_canvas(canvas, console->input + console->cursor, 1, view.cursor_x, y, false,
            (BoatColor) { 8, 15, 22, 255 });
    draw_label_canvas(canvas, console->notice[0] ? console->notice : "Esc close  PgUp/PgDn scroll",
        view.text_width, y + LINE_HEIGHT, ink);
    if (clip)
        boat_ui_canvas_end_scissor(canvas);
}

void wake_console_draw(
    const WakeConsole *console, int width, int height, const Texture2D *background)
{
    WakeConsoleView view = wake_console_view(console, width, height);
    if (!console->open || !view.text_width)
        return;
    if (background && background->id)
        draw_backdrop(*background, width, height, view.panel);
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(0, 0);
    wake_console_draw_canvas(&canvas, console, width, height, NULL, false);
}
