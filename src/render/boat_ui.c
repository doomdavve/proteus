#include "render/boat_ui.h"

#include "platform/boat_assets.h"
#include "platform/boat_bmfont.h"
#include "platform/boat_image.h"
#include "render/boat_raylib_types.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_ui_canvas_rl.h"

typedef struct {
    BoatBmFont metrics;
    Texture2D texture;
    bool loaded;
} BoatUiRlFont;

static BoatUiRlFont ui_face;
static BoatUiRlFont compact_face;
static BoatUiFonts rl_fonts;

static bool load_bmfont_face(const char *asset_rel, BoatUiRlFont *slot, BoatUiFont *out)
{
    char fnt_path[4096];
    char png_path[4096];
    if (!boat_asset_path(fnt_path, sizeof(fnt_path), asset_rel)) {
        return false;
    }
    if (!boat_bmfont_load_file(fnt_path, &slot->metrics)) {
        return false;
    }
    if (!boat_bmfont_resolve_page_path(
            fnt_path, slot->metrics.page_file, png_path, sizeof(png_path))) {
        boat_bmfont_free(&slot->metrics);
        return false;
    }
    BoatImage img = { 0 };
    if (!boat_image_load_png_file(png_path, &img)) {
        boat_bmfont_free(&slot->metrics);
        return false;
    }
    boat_ui_prepare_bmfont_atlas(&img);
    Texture2D tex = LoadTextureFromImage(boat_image_to_rl(img));
    boat_image_free(&img);
    if (!IsTextureValid(tex)) {
        boat_bmfont_free(&slot->metrics);
        return false;
    }
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    slot->texture = tex;
    slot->loaded = true;
    *out = (BoatUiFont) {
        .metrics = &slot->metrics,
        .atlas = boat_ui_texture_from_rl(tex),
        .cap_top = boat_bmfont_cap_top(&slot->metrics),
        .owns_metrics = false,
    };
    return true;
}

static void unload_bmfont_face(BoatUiRlFont *slot, BoatUiFont *out)
{
    if (slot->texture.id) {
        UnloadTexture(slot->texture);
    }
    boat_bmfont_free(&slot->metrics);
    *slot = (BoatUiRlFont) { 0 };
    *out = (BoatUiFont) { 0 };
}

const BoatUiFonts *boat_ui_rl_fonts(void) { return &rl_fonts; }

BoatUiPalette boat_ui_palette(void)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
    return (BoatUiPalette) {
        .panel = boat_color_to_rl(p.panel),
        .border = boat_color_to_rl(p.border),
        .edge = boat_color_to_rl(p.edge),
        .text = boat_color_to_rl(p.text),
        .selected = boat_color_to_rl(p.selected),
        .selected_text = boat_color_to_rl(p.selected_text),
        .accent = boat_color_to_rl(p.accent),
        .hint = boat_color_to_rl(p.hint),
        .shadow = boat_color_to_rl(p.shadow),
    };
}

bool boat_ui_load(void)
{
    if (ui_face.loaded && compact_face.loaded) {
        return true;
    }
    boat_ui_unload();
    if (!load_bmfont_face("fonts/m5x7.fnt", &ui_face, &rl_fonts.ui)) {
        boat_ui_unload();
        return false;
    }
    if (!load_bmfont_face("fonts/m3x6.fnt", &compact_face, &rl_fonts.compact)) {
        boat_ui_unload();
        return false;
    }
    return true;
}

void boat_ui_unload(void)
{
    unload_bmfont_face(&ui_face, &rl_fonts.ui);
    unload_bmfont_face(&compact_face, &rl_fonts.compact);
}

int boat_ui_width(const char *text, int size)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(0, 0);
    return boat_ui_canvas_text_width(&canvas, text, size);
}

void boat_ui_text(const char *text, int x, int y, int size, Color color)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(0, 0);
    boat_ui_canvas_text(&canvas, text, x, y, size, boat_color_from_rl(color));
}

int boat_ui_compact_width(const char *text)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(0, 0);
    return boat_ui_canvas_compact_width(&canvas, text);
}

// Instruments use the title's compact face. Standalone primitive review tools can
// retain their built-in lettering without loading any file-backed UI resources.
bool boat_ui_compact(const char *text, int center, int y, Color color)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(0, 0);
    return boat_ui_canvas_compact(&canvas, text, center, y, boat_color_from_rl(color));
}
