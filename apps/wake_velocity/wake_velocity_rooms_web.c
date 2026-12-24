// Rooms in the browser: ENet's functions over the page's WebRTC connection (web/rooms.js), and the
// public server list from beside the page. A browser cannot search the LAN or host.
#include "net/boat_net_enet.h"
#include "platform/host_clock.h"
#include "room/boat_server.h"
#include "wake_velocity/boat_directory.h"
#include "wake_velocity/wake_velocity_host.h"
#include "wake_velocity/wake_velocity_servers.h"

#include <emscripten.h>
#include <stdio.h>
#include <string.h>

#define NO_HOSTING "A browser cannot host a room."

// clang-format off
EM_JS_DEPS(wake_rooms, "$UTF8ToString,$stringToUTF8,$lengthBytesUTF8")
EM_ASYNC_JS(int, open_room, (const char *address, char *error, int size), {
    const problem = await Module.room.connect(UTF8ToString(address));
    stringToUTF8(problem, error, size);
    return problem ? 0 : 1;
})
EM_JS(void, close_room, (void), { Module.room.close(); })
EM_ASYNC_JS(void, wait_room, (double milliseconds), { await Module.room.wait(milliseconds); })
// The size of the next event's message, or -1 when there is no event.
EM_JS(int, next_event, (int *kind, int *channel, unsigned char *data), {
    const event = Module.room.next();
    if (!event) return -1;
    HEAP32[kind >> 2] = event.kind;
    HEAP32[channel >> 2] = event.channel || 0;
    if (event.data) HEAPU8.set(event.data, data);
    return event.data ? event.data.length : 0;
})
EM_JS(int, send_bytes, (int channel, const void *data, int size), {
    return Module.room.send(channel, HEAPU8.slice(data, data + size)) ? 1 : 0;
})
// The list arrives in OUT, and its size in STATE: -1 while loading and 0 when there is none.
EM_JS(void, fetch_servers, (char *out, int size, int *state), {
    HEAP32[state >> 2] = -1;
    Module.serverList().then(text => {
        const fits = lengthBytesUTF8(text) < size;
        HEAP32[state >> 2] = fits ? stringToUTF8(text, out, size) : 0;
    });
})
// clang-format on

struct BoatNetEnet {
    BoatNetTransportStats stats;
};

static bool poll_event(void *context, BoatNetEvent *event)
{
    BoatNetEnet *room = context;
    int kind, channel, size = next_event(&kind, &channel, event->data);
    if (size < 0)
        return false;
    event->kind = (BoatNetEventKind)kind;
    event->channel = (BoatNetChannel)channel;
    event->peer = 0;
    event->size = (size_t)size;
    if (event->kind == BOAT_NET_EVENT_MESSAGE) {
        ++room->stats.received;
        room->stats.received_bytes += event->size;
    }
    return true;
}

static bool send_message(
    void *context, unsigned peer, BoatNetChannel channel, const void *data, size_t size)
{
    BoatNetEnet *room = context;
    if (peer || channel >= BOAT_NET_CHANNELS || !size || size > BOAT_NET_MAX_MESSAGE
        || !send_bytes((int)channel, data, (int)size))
        return false;
    ++room->stats.sent;
    room->stats.sent_bytes += size;
    if (size > room->stats.max_message)
        room->stats.max_message = size;
    return true;
}

static void disconnect_peer(void *context, unsigned peer)
{
    (void)context;
    (void)peer;
    close_room();
}

static BoatNetTransportStats statistics(void *context) { return ((BoatNetEnet *)context)->stats; }

double boat_net_clock(void) { return host_clock_now(); }

// The page checks the address, so that it can give the reason.
bool boat_net_parse_endpoint(const char *text, char *host_out, size_t host_size, uint16_t *port)
{
    *port = 0;
    return (size_t)snprintf(host_out, host_size, "%s", text) < host_size;
}

bool boat_net_enet_startup(void) { return true; }
void boat_net_enet_cleanup(void) { }

BoatNetEnet *boat_net_enet_connect(const char *host, uint16_t port, char *error, size_t size)
{
    static BoatNetEnet room; // One at a time.
    (void)port;
    room = (BoatNetEnet) { 0 };
    return open_room(host, error, (int)size) ? &room : NULL;
}

BoatNetTransport boat_net_enet_transport(BoatNetEnet *enet)
{
    return (BoatNetTransport) { enet, poll_event, send_message, disconnect_peer, statistics };
}

void boat_net_enet_flush(BoatNetEnet *enet) { (void)enet; }

void boat_net_enet_wait(BoatNetEnet *enet, double seconds)
{
    (void)enet;
    wait_room(seconds * 1000);
}

void boat_net_enet_close(BoatNetEnet *enet, double seconds)
{
    (void)enet;
    (void)seconds;
    close_room();
}

static char listing[BOAT_DIRECTORY_BODY_MAX + 1];
static int listing_state; // As fetch_servers leaves it.
static bool loading, available;
static BoatDirectoryList servers;

void wake_servers_start(void) { wake_servers_refresh(); }
void wake_servers_stop(void) { }

void wake_servers_refresh(void)
{
    if (loading)
        return;
    loading = true;
    fetch_servers(listing, sizeof(listing), &listing_state);
}

void wake_servers_poll(void)
{
    if (!loading || listing_state < 0)
        return;
    loading = false;
    available
        = boat_directory_parse(listing, (size_t)listing_state, BOAT_DIRECTORY_BROWSER, &servers);
}

const BoatDirectoryList *wake_servers_list(void) { return &servers; }

void wake_servers_status(char *out, size_t size)
{
    snprintf(out, size, "%s", boat_directory_status_text(loading, available, servers.count));
}

WakeLanSearch *wake_lan_open(void) { return NULL; }
void wake_lan_query(WakeLanSearch *search) { (void)search; }

bool wake_lan_receive(WakeLanSearch *search, BoatNetLanRoom *room)
{
    (void)search;
    (void)room;
    return false;
}

void wake_lan_close(WakeLanSearch *search) { (void)search; }

bool net_host_start(NetHost *host, const NetHostOptions *options, char *error, size_t size)
{
    (void)host;
    (void)options;
    snprintf(error, size, NO_HOSTING);
    return false;
}

bool net_host_poll(NetHost *host, char *error, size_t size)
{
    (void)host;
    snprintf(error, size, NO_HOSTING);
    return false;
}

void net_host_stop(NetHost *host) { (void)host; }

int boat_server_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    fprintf(stderr, "%s\n", NO_HOSTING);
    return 1;
}
