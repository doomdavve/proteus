#ifndef PROTEUS_BOAT_RADIO_H
#define PROTEUS_BOAT_RADIO_H

#include <stdbool.h>
#include <stdint.h>

enum { BOAT_RADIO_QUEUE = 8, BOAT_RADIO_TEXT = 160, BOAT_RADIO_PLACES = 32 };

typedef enum {
    BOAT_RADIO_HELM,
    BOAT_RADIO_HARBOURMASTER,
    BOAT_RADIO_COAST_GUARD,
    BOAT_RADIO_LOCAL
} BoatRadioSpeaker;

typedef enum { BOAT_RADIO_AMBIENT, BOAT_RADIO_STORY, BOAT_RADIO_URGENT } BoatRadioPriority;

typedef struct {
    BoatRadioSpeaker speaker;
    unsigned channel;
    BoatRadioPriority priority;
    unsigned coalesce_key; // Zero disables deduplication. 1..32 are reserved for named places.
    double min_cooldown;
    char text[BOAT_RADIO_TEXT], spoken_text[BOAT_RADIO_TEXT];
    bool silent; // Only to be read: the voice cannot say it.
} BoatRadioMessage;

// Zero-initialize per trip. Times are caller-supplied seconds. Rewinding clears the trip.
typedef struct {
    BoatRadioMessage current, pending[BOAT_RADIO_QUEUE];
    unsigned count;
    bool active;
    uint64_t serial;
    double started, until, previous;
    struct {
        unsigned key;
        double until;
    } cooldown[BOAT_RADIO_PLACES + BOAT_RADIO_QUEUE];
    uint32_t inside;
    unsigned arrivals, reports, antics; // Calls of each sort so far, which vary their words.
    bool capsized, airborne; // At the last look, with when it left the water.
    double left_water;
    bool foreign; // Set by the caller: a package's words are not in English, which is all that the
                  // voice can read.
} BoatRadio;

// Copies the message. Equal priorities keep FIFO order. Full queues reject new messages
// unless a higher priority can replace the newest ambient line.
bool boat_radio_enqueue(BoatRadio *radio, const BoatRadioMessage *message, double now);
// Starts the next transmission if idle. Urgent traffic interrupts ambient only.
const BoatRadioMessage *boat_radio_update(BoatRadio *radio, double now);
// Extend a caption through the end of a voice clip starting now, plus a short reading tail.
void boat_radio_bind(BoatRadio *radio, double now, double duration);
// Restart the most recent transmission without disturbing pending traffic or cooldowns.
bool boat_radio_replay(BoatRadio *radio, double now);

#endif
