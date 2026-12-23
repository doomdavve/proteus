#ifndef PROTEUS_BOAT_PLUGIN_STAGE_BACKEND_H
#define PROTEUS_BOAT_PLUGIN_STAGE_BACKEND_H
// Private to boat_plugin_stage.c and its CMake-selected backend: boat_plugin_stage_posix.c or
// boat_plugin_stage_windows.c. Common staging owns requests, wire
// framing, limits, deadlines and revision validity; a backend owns launch, polling, byte
// transfer, termination and its handles. No other file includes this header.
#include <stddef.h>
#include <stdio.h>

typedef enum {
    BOAT_PLUGIN_WORKER_STAGE, // --plugin-stage-worker
    BOAT_PLUGIN_WORKER_QUERY, // --plugin-query-worker
} BoatPluginWorkerRole;

typedef enum {
    BOAT_PLUGIN_WORKER_RUNNING = 0,
    BOAT_PLUGIN_WORKER_SUCCEEDED, // Exited 0; RESPONSE holds its reply.
    BOAT_PLUGIN_WORKER_FAILED, // Exited non-zero; RESPONSE holds its reply.
    BOAT_PLUGIN_WORKER_BROKEN, // Poll failed.
    BOAT_PLUGIN_WORKER_UNREADABLE, // Completed, but its reply could not be transferred.
} BoatPluginWorkerState;

typedef struct BoatPluginWorker BoatPluginWorker;

// Worker side: switch stdin/stdout to binary before reading a request.
void boat_plugin_worker_binary_stdio(void);
// Launch a disposable worker for the REQUEST_SIZE bytes in REQUEST, rewound to its start; the
// reply is collected into RESPONSE.
// The caller keeps owning both files and must not close them before boat_plugin_worker_close.
// NULL when the worker could not be started; nothing is left to release then.
BoatPluginWorker *boat_plugin_worker_start(const char *executable, BoatPluginWorkerRole role,
    FILE *request, size_t request_size, FILE *response);
// Never blocks. On BROKEN or UNREADABLE, *REASON names the failure for diagnostics.
BoatPluginWorkerState boat_plugin_worker_poll(
    BoatPluginWorker *worker, FILE *response, const char **reason);
// Kill and reap, or terminate, a worker still running; release every backend resource. Safe on
// NULL, after any poll result and after a deadline or stale rejection.
void boat_plugin_worker_close(BoatPluginWorker *worker);
#endif
