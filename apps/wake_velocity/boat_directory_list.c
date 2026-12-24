// The server list's format, for the native game and the browser.
#include "net/boat_net_enet.h"
#include "wake_velocity/boat_directory.h"
#include "json/boat_json.h"

#include <string.h>

#define NAME_CHARACTERS "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-"
enum { TOKENS_MAX = 2048 };

static bool native_endpoint(const char *address)
{
    char host[64];
    uint16_t port;
    return boat_net_parse_endpoint(address, host, sizeof(host), &port)
        && strspn(host, NAME_CHARACTERS) == strlen(host);
}

// Public rooms are reached from pages on https, which may open no other sockets.
static bool secure_url(const char *address)
{
    return !strncmp(address, "wss://", 6) && address[6]
        && strspn(address + 6, NAME_CHARACTERS ":/_") == strlen(address + 6);
}

bool boat_directory_parse(
    const char *json, size_t length, BoatDirectoryClient client, BoatDirectoryList *out)
{
    if (!json || !out || length > BOAT_DIRECTORY_BODY_MAX || memchr(json, 0, length))
        return false;
    jsmntok_t tokens[TOKENS_MAX];
    int count = boat_json_parse(json, length, tokens, TOKENS_MAX);
    if (count < 0)
        return false;
    int version = boat_json_member(json, tokens, count, 0, "version");
    int servers = boat_json_member(json, tokens, count, 0, "servers"), v;
    if (version < 0 || servers < 0 || !boat_json_int(json, &tokens[version], &v) || v != 1
        || tokens[servers].type != JSMN_ARRAY || tokens[servers].size > BOAT_DIRECTORY_MAX)
        return false;
    BoatDirectoryList list = { 0 };
    for (int i = servers + 1; i < count && tokens[i].start < tokens[servers].end;
        i = boat_json_next(tokens, count, i)) {
        if (tokens[i].type != JSMN_OBJECT)
            return false;
        int name = boat_json_member(json, tokens, count, i, "name");
        int desc = boat_json_member(json, tokens, count, i, "description");
        int address = boat_json_member(
            json, tokens, count, i, client == BOAT_DIRECTORY_BROWSER ? "websocket" : "native");
        int protocol = boat_json_member(json, tokens, count, i, "protocol");
        int physics = boat_json_member(json, tokens, count, i, "physics");
        if (name < 0 || desc < 0 || address == -2 || protocol < 0 || physics < 0)
            return false;
        BoatDirectoryEntry entry = { 0 };
        if (!boat_json_text(json, &tokens[name], entry.name, sizeof(entry.name))
            || !boat_json_text(json, &tokens[desc], entry.description, sizeof(entry.description))
            || !boat_json_int(json, &tokens[protocol], &entry.protocol)
            || !boat_json_int(json, &tokens[physics], &entry.physics))
            return false;
        if (address < 0)
            continue;
        if (!boat_json_text(json, &tokens[address], entry.address, sizeof(entry.address))
            || !(client == BOAT_DIRECTORY_BROWSER ? secure_url(entry.address)
                                                  : native_endpoint(entry.address)))
            return false;
        list.entries[list.count++] = entry;
    }
    *out = list;
    return true;
}

const char *boat_directory_status_text(bool loading, bool available, unsigned count)
{
    return loading   ? "LOADING SERVER LIST..."
        : !available ? "LIST UNAVAILABLE; MANUAL ADDRESS STILL WORKS"
        : !count     ? "NO PUBLIC SERVERS LISTED"
                     : "CHOOSE A SERVER; ENTER TO JOIN";
}
