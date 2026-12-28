#include "wake_velocity/wake_command.h"

#include "core/boat_scene_definition.h"
#include "plugins/boat_plugin_image.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static void emit(WakeCommand *command, const char *format, ...)
{
    if (!command->print && !command->tee)
        return;
    char line[192];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    if (command->print)
        command->print(command->context, line);
    if (command->tee)
        command->tee(command->tee_context, line);
}

static const char *trim(const char *line)
{
    while (*line == ' ' || *line == '\t' || *line == '\n' || *line == '\r')
        ++line;
    return line;
}

static bool builder_add(char *out, size_t capacity, size_t *at, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    int n = vsnprintf(out + *at, capacity - *at, format, arguments);
    va_end(arguments);
    if (n < 0 || (size_t)n >= capacity - *at)
        return false;
    *at += (size_t)n;
    return true;
}

size_t wake_command_source(
    const WakeCommand *command, const char *base, size_t base_size, char *out, size_t capacity)
{
    size_t at = 0;
    if (!builder_add(out, capacity, &at, "local def = (function()\n"))
        return 0;
    if (base_size >= capacity - at)
        return 0;
    memcpy(out + at, base, base_size);
    at += base_size;
    if (base_size && base[base_size - 1] != '\n' && !builder_add(out, capacity, &at, "\n"))
        return 0;
    if (!builder_add(out, capacity, &at, "end)()\n"))
        return 0;
    for (unsigned i = 0; i < command->chunk_count; ++i)
        if (!builder_add(
                out, capacity, &at, "do %s end -- console %u\n", command->chunks[i], i + 1))
            return 0;
    if (!builder_add(out, capacity, &at, "return def\n"))
        return 0;
    return at;
}

// Captures the package entry once and moves a runtime session to authoring. A query can run in
// runtime mode; only an edit changes the mode.
static bool prepare_base(WakeCommand *command, WakePlugin *plugin, bool edit)
{
    if (edit && !plugin->authoring && !wake_plugin_promote(plugin)) {
        emit(command, "PROMOTION FAILED: %.150s", plugin->host.diagnostic.message);
        return false;
    }
    if (command->base_ready)
        return true;
    const char *text;
    size_t size = wake_plugin_source(plugin, &text);
    if (!size || size > sizeof(command->base)) {
        emit(command, "THE ACTIVE PACKAGE HAS NO SOURCE TO EDIT");
        return false;
    }
    // A package with modules is a source image: the console wraps its entry and keeps its modules.
    if (boat_plugin_image_is(text, size)) {
        BoatPluginImageFile files[BOAT_PLUGIN_MODULES_MAX + 1];
        unsigned count;
        if (!boat_plugin_image_unpack(text, size, files, &count)
            || files[0].size > sizeof(command->base)) {
            emit(command, "THE ACTIVE PACKAGE HAS NO SOURCE TO EDIT");
            return false;
        }
        text = files[0].data;
        size = files[0].size;
    }
    memcpy(command->base, text, size);
    command->base_size = size;
    command->base_ready = true;
    command->counts[1] = 0;
    command->counts_known[1] = true;
    command->last_revision = 1;
    return true;
}

// The staged form of WRAPPED, an edited entry: itself for a single-file package, otherwise the
// active image with that entry in place of its own (the modules are never edited here).
static size_t stage_form(
    const WakePlugin *plugin, const char *wrapped, size_t wrapped_size, char *out, size_t capacity)
{
    const char *active;
    size_t active_size = wake_plugin_source(plugin, &active);
    BoatPluginImageFile files[BOAT_PLUGIN_MODULES_MAX + 1];
    unsigned count;
    if (!boat_plugin_image_is(active, active_size)) {
        if (wrapped_size > capacity)
            return 0;
        memcpy(out, wrapped, wrapped_size);
        return wrapped_size;
    }
    size_t written;
    if (!boat_plugin_image_unpack(active, active_size, files, &count))
        return 0;
    files[0].data = wrapped;
    files[0].size = wrapped_size;
    return boat_plugin_image_pack(files, count, out, capacity, &written) ? written : 0;
}

static bool submit_edit(
    WakeCommand *command, WakePlugin *plugin, BoatSession *session, const char *line, double now)
{
    size_t length = strlen(line);
    if (!length || length >= WAKE_COMMAND_CHUNK_TEXT) {
        emit(command, "EDIT IS EMPTY OR LONGER THAN %d CHARACTERS", WAKE_COMMAND_CHUNK_TEXT - 1);
        return false;
    }
    if (strchr(line, '\n') || strchr(line, '\r')) {
        emit(command, "ONE EDIT PER LINE");
        return false;
    }
    if (command->chunk_count == WAKE_COMMAND_CHUNKS) {
        emit(command, "EDIT LIMIT REACHED (%d); /undo OR /save", WAKE_COMMAND_CHUNKS);
        return false;
    }
    if (plugin->staging) {
        emit(command, "AN EDIT IS STAGING; WAIT OR /discard");
        return false;
    }
    if (!prepare_base(command, plugin, true))
        return false;
    snprintf(command->chunks[command->chunk_count], WAKE_COMMAND_CHUNK_TEXT, "%s", line);
    ++command->chunk_count;
    static char source[BOAT_PLUGIN_SOURCE_MAX];
    size_t size
        = wake_command_source(command, command->base, command->base_size, source, sizeof(source));
    if (!size) {
        --command->chunk_count;
        emit(command, "SOURCE LIMIT (%d BYTES) REACHED; /undo OR /save", BOAT_PLUGIN_SOURCE_MAX);
        return false;
    }
    static char staged[BOAT_PLUGIN_SOURCE_MAX];
    size = stage_form(plugin, source, size, staged, sizeof(staged));
    if (!size) {
        --command->chunk_count;
        emit(command, "SOURCE LIMIT (%d BYTES) REACHED; /undo OR /save", BOAT_PLUGIN_SOURCE_MAX);
        return false;
    }
    command->chunk = command->chunk_count;
    command->pending = true;
    wake_plugin_stage_source(plugin, session, staged, size, now);
    if (!plugin->staging) {
        command->pending = false;
        --command->chunk_count;
        const BoatPluginDiagnostic *d = &plugin->host.diagnostic;
        emit(command, "CANNOT STAGE THE EDIT%s%s", d->message[0] ? ": " : "", d->message);
        return false;
    }
    return false;
}

static bool submit_query(
    WakeCommand *command, WakePlugin *plugin, const char *expression, double now)
{
    if (command->query_pending) {
        emit(command, "A QUERY IS STILL RUNNING");
        return false;
    }
    if (plugin->staging) {
        emit(command, "AN EDIT IS STAGING; WAIT FOR ITS RESULT");
        return false;
    }
    if (!prepare_base(command, plugin, false))
        return false;
    static char source[BOAT_PLUGIN_SOURCE_MAX];
    size_t size
        = wake_command_source(command, command->base, command->base_size, source, sizeof(source));
    static char staged[BOAT_PLUGIN_SOURCE_MAX];
    if (size)
        size = stage_form(plugin, source, size, staged, sizeof(staged));
    if (!size || !wake_plugin_query_begin(plugin, staged, size, expression, now)) {
        emit(command, "CANNOT RUN THE ISOLATED QUERY");
        return false;
    }
    command->query_pending = true;
    return false;
}

static void print_capabilities(WakeCommand *command, const WakePlugin *plugin)
{
    if (!plugin->host.depth) {
        emit(command, "NO ACTIVE PACKAGE");
        return;
    }
    const BoatPluginManifest *m = &boat_plugin_host_active(&plugin->host)->manifest;
    emit(command, "%s.define", m->kind[0] ? m->kind : "none");
    if (m->scene)
        emit(command, "scene.define");
    if (m->places)
        emit(command, "objective.places");
    else if (m->objective)
        emit(command, "objective.hud");
    if (m->timers)
        emit(command, "objective.timers");
    if (m->music_define)
        emit(command, "music.define");
    if (m->music_control)
        emit(command, "music.control");
}

static void print_recipes(WakeCommand *command)
{
    for (unsigned i = 0; i < BOAT_SCENE_BERTH_RECIPES; ++i)
        emit(command, "%s", boat_scene_berth_recipe_name((BoatSceneBerthRecipe)i));
}

static void print_anchors(WakeCommand *command, const WakePlugin *plugin)
{
    if (!plugin->host.depth || plugin->host.kind != BOAT_PLUGIN_KIND_VOYAGE
        || !boat_plugin_host_active(&plugin->host)->voyage.route.shelter_count) {
        emit(command, "NO VOYAGE ANCHORS IN THIS SESSION");
        return;
    }
    const BoatPluginRevision *active = boat_plugin_host_active(&plugin->host);
    const BoatVoyageRoute *route = &active->voyage.route;
    for (unsigned i = 0; i < route->shelter_count; ++i)
        emit(command, "%u %-12s %-10s %.0f, %.0f", i + 1, active->voyage.shelter_ids[i],
            route->shelters[i].name, route->shelters[i].position.x, route->shelters[i].position.y);
}

void wake_command_status(
    const WakeCommand *command, const WakePlugin *plugin, char *out, size_t capacity)
{
    const BoatPluginRevision *active = boat_plugin_host_active(&plugin->host);
    const BoatPluginRevision *held = boat_plugin_host_held(&plugin->host);
    snprintf(out, capacity, "R%u %s [%s @ %s] CHUNKS %u%s%s", active->number, active->manifest.name,
        active->manifest.kind, active->manifest.location, command->chunk_count,
        command->pending ? " STAGING" : "",
        held ? boat_plugin_change_name(plugin->host.change) : "");
}

static const struct {
    const char *name, *usage, *description;
} help[] = {
    { "help", "/help [COMMAND]", "List commands or explain one." },
    { "status", "/status", "Show package, revision and boat state." },
    { "capabilities", "/capabilities", "List this package's granted features." },
    { "recipes", "/recipes", "List available berth boat recipes." },
    { "anchors", "/anchors", "List voyage shelters and coordinates." },
    { "undo", "/undo", "Discard pending work, or undo a revision." },
    { "discard", "/discard", "Cancel the staging or held edit." },
    { "apply", "/apply", "Apply a held edit; may restart play." },
    { "restart", "/restart", "Restart play with the active revision." },
    { "clear", "/clear", "Clear output; keep input and history." },
    { "save", "/save DIR", "Save a package." },
    { "capability", "/capability scene.define", "Grant scene editing to this voyage." },
    { "work", "/work pose|clock-report ...",
        "Working harbour: pose swing|deck|approach; clock-report FILE|stop." },
};

unsigned wake_command_completions(const char *prefix, const char **matches, unsigned capacity)
{
    unsigned count = 0;
    size_t length = strlen(prefix);
    for (unsigned i = 0; i < sizeof(help) / sizeof(help[0]) && count < capacity; ++i)
        if (!strncmp(prefix, help[i].name, length))
            matches[count++] = help[i].name;
    return count;
}

static void print_help(WakeCommand *command, const char *topic)
{
    topic = trim(topic);
    if (*topic == '/')
        ++topic;
    if (!*topic) {
        emit(command, "Enter runs a line. Esc closes.");
        emit(command, "The world runs with a neutral helm.");
        emit(command, "Lua edits def: the package's table.");
        emit(command, "= def.scene   Read without changing it.");
        emit(command, "Edits stage safely; /undo reverses them.");
        emit(command, "Up/Down history; Left/Right Home/End edit.");
        emit(command, "Tab completes commands; Shift+Tab goes back.");
        emit(command, "PgUp/PgDn or wheel scrolls output.");
        emit(command, "Ctrl/Cmd+C copies the latest command + output.");
        emit(command, "Ctrl/Cmd+Shift+C copies all retained output.");
        emit(command, "Ctrl/Cmd+V pastes one line; Enter runs it.");
        emit(command, "Commands (/help status explains one):");
    }
    bool found = false;
    for (unsigned i = 0; i < sizeof(help) / sizeof(help[0]); ++i)
        if (!*topic || !strcmp(topic, help[i].name)) {
            emit(command, "%s", help[i].usage);
            emit(command, "  %s", help[i].description);
            found = true;
        }
    if (!found)
        emit(command, "No help for '%s'. Try /help.", topic);
}

static bool run_command(
    WakeCommand *command, WakePlugin *plugin, BoatSession *session, const char *line, double now)
{
    if (!strncmp(line, "/help", 5) && (!line[5] || line[5] == ' ')) {
        print_help(command, line + 5);
        return false;
    }
    if (!strcmp(line, "/clear")) {
        if (command->clear)
            command->clear(command->context);
        return false;
    }
    if (!strcmp(line, "/status")) {
        char status[256];
        wake_command_status(command, plugin, status, sizeof(status));
        emit(command, "%s", status);
        emit(command, "TICK %llu  BOAT %.1f, %.1f  HEADING %.2f", (unsigned long long)session->tick,
            session->boat.position.x, session->boat.position.y, session->boat.heading);
        if (plugin->staging)
            emit(command, "ONE EDIT IS STAGING");
        if (plugin->query)
            emit(command, "ONE QUERY IS RUNNING");
        if (plugin->directory)
            emit(command, "DIRECTORY %s", plugin->directory);
        return false;
    }
    if (!strcmp(line, "/capabilities")) {
        print_capabilities(command, plugin);
        return false;
    }
    if (!strcmp(line, "/recipes")) {
        print_recipes(command);
        return false;
    }
    if (!strcmp(line, "/anchors")) {
        print_anchors(command, plugin);
        return false;
    }
    if (!strncmp(line, "/capability ", 12)) {
        char message[192];
        const char *name = trim(line + 12);
        if (wake_plugin_grant(plugin, name, message, sizeof(message)))
            emit(command, "GRANTED %s", name);
        else
            emit(command, "REFUSED: %s", message);
        return false;
    }
    if (!strncmp(line, "/save", 5) && (line[5] == ' ' || !line[5])) {
        const char *directory = trim(line + 5);
        if (!*directory) {
            emit(command, "USAGE: /save DIR");
            return false;
        }
        char message[256];
        message[0] = 0;
        if (command->save
            && command->save(command->context, plugin, directory, message, sizeof(message)))
            emit(command, "%s", message);
        else
            emit(command, "NOT SAVED%s%s", message[0] ? ": " : "", message);
        return false;
    }
    if (!strcmp(line, "/apply")) {
        if (plugin->staging) {
            emit(command, "THE EDIT IS STILL STAGING");
            return false;
        }
        bool restart = wake_plugin_frame(plugin, session, false, false, true, now);
        emit(command, "%s", plugin->status);
        return restart;
    }
    if (!strcmp(line, "/discard")) {
        if (!plugin->staging && !boat_plugin_host_held(&plugin->host)) {
            emit(command, "NOTHING IS HELD");
            return false;
        }
        command->pending = false;
        bool restart = wake_plugin_frame(plugin, session, false, true, false, now);
        if (command->chunk_count && command->chunk == command->chunk_count)
            --command->chunk_count;
        emit(command, "%s", plugin->status);
        return restart;
    }
    if (!strcmp(line, "/undo")) {
        bool restart = wake_plugin_frame(plugin, session, false, true, false, now);
        emit(command, "%s", plugin->status);
        return restart;
    }
    if (!strncmp(line, "/work", 5) && (line[5] == ' ' || !line[5])) {
        char name[32] = "", message[192] = "";
        const char *rest = trim(line + 5);
        size_t n = strcspn(rest, " \t");
        if (!command->work) {
            emit(command, "NO WORKING HARBOUR IN THIS SESSION");
            return false;
        }
        if (!n || n >= sizeof(name)) {
            emit(command, "USAGE: /work pose swing|deck|approach");
            emit(command, "       /work clock-report FILE|stop");
            return false;
        }
        memcpy(name, rest, n);
        name[n] = 0;
        bool ok
            = command->work(command->work_context, name, trim(rest + n), message, sizeof(message));
        emit(command, "%s%s", ok ? "" : "REFUSED: ", message);
        return false;
    }
    if (!strcmp(line, "/restart")) {
        emit(command, "RESTARTING THE SESSION");
        return true;
    }
    emit(command, "UNKNOWN COMMAND %s; TRY /help", line);
    return false;
}

bool wake_command_submit(
    WakeCommand *command, WakePlugin *plugin, BoatSession *session, const char *line, double now)
{
    line = trim(line);
    if (!*line)
        return false;
    if (*line == '=')
        return submit_query(command, plugin, trim(line + 1), now);
    if (*line == '/')
        return run_command(command, plugin, session, line, now);
    return submit_edit(command, plugin, session, line, now);
}

bool wake_command_frame(WakeCommand *command, WakePlugin *plugin, BoatSession *session, double now)
{
    (void)session;
    if (plugin->host.depth) {
        unsigned revision = boat_plugin_host_active(&plugin->host)->number;
        if (revision != command->last_revision && revision < 256) {
            if (command->counts_known[revision])
                command->chunk_count = command->counts[revision];
            else {
                command->counts[revision] = command->chunk_count;
                command->counts_known[revision] = true;
            }
            command->last_revision = revision;
        }
    }
    if (command->pending && !plugin->staging) {
        command->pending = false;
        if (plugin->host.diagnostic.status != BOAT_PLUGIN_OK) {
            if (command->chunk_count && command->chunk == command->chunk_count)
                --command->chunk_count;
            emit(command, "CONSOLE %u REJECTED: %s", command->chunk,
                plugin->host.diagnostic.message);
            emit(command, "ACTIVE REVISION KEPT");
        } else {
            unsigned revision = plugin->host.held ? boat_plugin_host_held(&plugin->host)->number
                : plugin->host.depth              ? boat_plugin_host_active(&plugin->host)->number
                                                  : 0;
            if (revision && revision < 256) {
                command->counts[revision] = command->chunk_count;
                command->counts_known[revision] = true;
            }
            emit(command, "CONSOLE %u %s", command->chunk, plugin->status);
            if (plugin->detail[0])
                emit(command, "%s", plugin->detail);
        }
    }
    if (command->query_pending) {
        static char text[BOAT_PLUGIN_QUERY_REPLY_MAX];
        int result = wake_plugin_query_result(plugin, text, sizeof(text), now);
        if (result) {
            command->query_pending = false;
            if (result > 0)
                emit(command, "%s", text);
            else
                emit(command, "QUERY FAILED: %s", text);
        }
    }
    return false;
}

void wake_command_init(WakeCommand *command, WakeCommandPrint print, WakeCommandClear clear,
    WakeCommandSave save, void *context)
{
    memset(command, 0, sizeof(*command));
    command->print = print;
    command->clear = clear;
    command->save = save;
    command->context = context;
}

void wake_command_tee(WakeCommand *command, WakeCommandPrint tee, void *context)
{
    command->tee = tee;
    command->tee_context = context;
}

void wake_command_work(WakeCommand *command, WakeCommandWork work, void *context)
{
    command->work = work;
    command->work_context = context;
}
