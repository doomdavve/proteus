#include "core/boat_radio.h"

#include <math.h>
#include <string.h>

static void advance(BoatRadio *r, double now)
{
    if (now < r->previous)
        *r = (BoatRadio) { .serial = r->serial };
    r->previous = now;
    if (now >= r->until)
        r->active = false;
}

bool boat_radio_enqueue(BoatRadio *r, const BoatRadioMessage *message, double now)
{
    BoatRadioMessage m = *message;
    advance(r, now);
    if (!m.text[0] || !memchr(m.text, 0, sizeof(m.text))
        || !memchr(m.spoken_text, 0, sizeof(m.spoken_text)))
        return false;
    unsigned key = m.coalesce_key;
    if (key) {
        if (r->active && r->current.coalesce_key == key)
            return false;
        for (unsigned i = 0; i < r->count; ++i)
            if (r->pending[i].coalesce_key == key)
                return false;
        for (unsigned i = 0; i < sizeof(r->cooldown) / sizeof(r->cooldown[0]); ++i)
            if (r->cooldown[i].key == key && now < r->cooldown[i].until)
                return false;
    }

    if (r->count == BOAT_RADIO_QUEUE) {
        if (m.priority == BOAT_RADIO_AMBIENT
            || r->pending[r->count - 1].priority != BOAT_RADIO_AMBIENT)
            return false;
        --r->count;
    }
    unsigned at = r->count++;
    while (at && r->pending[at - 1].priority < m.priority) {
        r->pending[at] = r->pending[at - 1];
        --at;
    }
    r->pending[at] = m;
    return true;
}

static void start(BoatRadio *r, double now)
{
    unsigned words = 0;
    const char *text = r->current.text;
    for (unsigned i = 0; text[i]; ++i)
        if (text[i] != ' ' && (!i || text[i - 1] == ' '))
            ++words;
    r->active = true;
    ++r->serial;
    r->started = now;
    r->until = now + fmax(4, 1 + 0.45 * words);
}

const BoatRadioMessage *boat_radio_update(BoatRadio *r, double now)
{
    advance(r, now);
    if (r->count
        && (!r->active
            || (r->current.priority == BOAT_RADIO_AMBIENT
                && r->pending[0].priority == BOAT_RADIO_URGENT))) {
        r->current = r->pending[0];
        --r->count;
        memmove(r->pending, r->pending + 1, r->count * sizeof(r->pending[0]));
        start(r, now);
        // Only delivered messages consume cooldown. Recycle the earliest expiry first.
        if (r->current.coalesce_key && r->current.min_cooldown > 0) {
            unsigned slot = 0;
            for (unsigned i = 1; i < sizeof(r->cooldown) / sizeof(r->cooldown[0]); ++i)
                if (r->cooldown[i].until < r->cooldown[slot].until)
                    slot = i;
            r->cooldown[slot].key = r->current.coalesce_key;
            r->cooldown[slot].until = now + r->current.min_cooldown;
        }
    }
    return r->active ? &r->current : NULL;
}

void boat_radio_bind(BoatRadio *r, double now, double duration)
{
    if (r->active && isfinite(duration) && duration > 0)
        r->until = fmax(r->until, now + duration + 0.5);
}

bool boat_radio_replay(BoatRadio *r, double now)
{
    advance(r, now);
    if (!r->current.text[0])
        return false;
    start(r, now);
    return true;
}
