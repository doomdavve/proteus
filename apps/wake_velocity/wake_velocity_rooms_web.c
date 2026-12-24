// Rooms in the browser (docs/BROWSER_CLIENT_PLAN.md, BC4): there is no transport yet, so the server
// list and the LAN search stay empty and joining or hosting reports why. The rest of the network
// library runs as usual; single player is a local authority.
#include "net/boat_net_enet.h"
#include "room/boat_server.h"
#include "wake_velocity/wake_velocity_host.h"
#include "wake_velocity/wake_velocity_servers.h"

#include "platform/host_clock.h"

#include <stdio.h>

#define NO_ROOMS "Rooms are not in the browser yet."

void wake_servers_start(void) { }
void wake_servers_stop(void) { }
void wake_servers_refresh(void) { }
void wake_servers_poll(void) { }
int wake_servers_count(void) { return 0; }

bool wake_servers_compatible(int index, int protocol, int physics)
{
    (void)index;
    (void)protocol;
    (void)physics;
    return false;
}

void wake_servers_text(int index, WakeServerField field, char *out, size_t size)
{
    (void)index;
    (void)field;
    snprintf(out, size, "%s", "");
}

void wake_servers_status(char *out, size_t size) { snprintf(out, size, NO_ROOMS); }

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
    snprintf(error, size, NO_ROOMS);
    return false;
}

bool net_host_poll(NetHost *host, char *error, size_t size)
{
    (void)host;
    snprintf(error, size, NO_ROOMS);
    return false;
}

void net_host_stop(NetHost *host) { (void)host; }

int boat_server_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    fprintf(stderr, "%s\n", NO_ROOMS);
    return 1;
}

double boat_net_clock(void) { return host_clock_now(); }

// Any address is accepted, so that connecting can give the reason.
bool boat_net_parse_endpoint(const char *text, char *host_out, size_t host_size, uint16_t *port)
{
    snprintf(host_out, host_size, "%s", text);
    *port = 0;
    return true;
}

bool boat_net_enet_startup(void) { return true; }
void boat_net_enet_cleanup(void) { }

BoatNetEnet *boat_net_enet_connect(const char *host, uint16_t port, char *error, size_t size)
{
    (void)host;
    (void)port;
    snprintf(error, size, NO_ROOMS);
    return NULL;
}

// Never called: nothing connects.
BoatNetTransport boat_net_enet_transport(BoatNetEnet *enet)
{
    (void)enet;
    return (BoatNetTransport) { 0 };
}

void boat_net_enet_flush(BoatNetEnet *enet) { (void)enet; }

void boat_net_enet_wait(BoatNetEnet *enet, double seconds)
{
    (void)enet;
    (void)seconds;
}

void boat_net_enet_close(BoatNetEnet *enet, double seconds)
{
    (void)enet;
    (void)seconds;
}
