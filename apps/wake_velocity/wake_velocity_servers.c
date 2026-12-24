#include "wake_velocity/wake_velocity_servers.h"
#include "net/boat_net_enet.h"
#include "wake_velocity/boat_directory.h"
#include <stdio.h>
#include <stdlib.h>

static BoatDirectory *directory;

void wake_servers_start(void)
{
    directory = boat_directory_create();
    boat_directory_refresh(directory);
}

void wake_servers_stop(void)
{
    boat_directory_destroy(directory);
    directory = NULL;
}

void wake_servers_refresh(void) { boat_directory_refresh(directory); }
void wake_servers_poll(void) { boat_directory_poll(directory); }
const BoatDirectoryList *wake_servers_list(void) { return boat_directory_list(directory); }

void wake_servers_status(char *out, size_t size)
{
    snprintf(out, size, "%s", boat_directory_status(directory));
}

struct WakeLanSearch {
    BoatNetLan *lan;
};

WakeLanSearch *wake_lan_open(void)
{
    if (!boat_net_enet_startup())
        return NULL;
    char error[160];
    BoatNetLan *lan = boat_net_lan_search(error, sizeof(error));
    if (!lan) {
        boat_net_enet_cleanup();
        return NULL;
    }
    WakeLanSearch *search = malloc(sizeof(*search));
    if (!search) {
        boat_net_lan_close(lan);
        boat_net_enet_cleanup();
        return NULL;
    }
    search->lan = lan;
    return search;
}

void wake_lan_query(WakeLanSearch *search)
{
    boat_net_lan_query(search->lan, BOAT_NET_DISCOVERY_PORT);
}

bool wake_lan_receive(WakeLanSearch *search, BoatNetLanRoom *room)
{
    return boat_net_lan_receive(search->lan, room);
}

void wake_lan_close(WakeLanSearch *search)
{
    if (!search)
        return;
    boat_net_lan_close(search->lan);
    boat_net_enet_cleanup();
    free(search);
}
