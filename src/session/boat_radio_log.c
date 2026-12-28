#include "session/boat_radio_log.h"

#include "core/boat_clock.h"
#include "session/boat_radio_quips.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// The US voice spells out some uppercase names. Give it mixed case and ASCII vowels
// while keeping the map's original spelling in the caption.
static void speak_name(char out[32], const char *name)
{
    size_t n = 0;
    const unsigned char *p = (const unsigned char *)name;
    while (*p && n < 31) {
        unsigned char c = *p++;
        if (c == 0xc3 && *p) {
            switch (*p++ | 32) {
            case 0xa4:
            case 0xa5:
            case 0xa6:
                c = 'a';
                break;
            case 0xb6:
            case 0xb8:
                c = 'o';
                break;
            case 0xbc:
                c = 'u';
                break;
            case 0xa9:
                c = 'e';
                break;
            default:
                continue;
            }
        }
        if (c < 32 || c >= 127)
            continue;
        if (n && out[n - 1] != ' ' && c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        out[n++] = (char)c;
    }
    out[n] = 0;
}

static const char *number(unsigned n, char out[32])
{
    static const char *const small[] = { "zero", "one", "two", "three", "four", "five", "six",
        "seven", "eight", "nine", "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen",
        "sixteen", "seventeen", "eighteen", "nineteen" };
    static const char *const tens[]
        = { "", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety" };
    if (n < 20)
        return small[n];
    if (n >= 100)
        snprintf(out, 32, "%u", n);
    else if (n % 10 == 0)
        return tens[n / 10];
    else
        snprintf(out, 32, "%s %s", tens[n / 10], small[n % 10]);
    return out;
}

static void add(BoatRadioMessage *m, const char *quip)
{
    size_t n = strlen(m->text), k = strlen(m->spoken_text);
    snprintf(m->text + n, sizeof(m->text) - n, "%s%s", n ? " " : "", quip);
    snprintf(m->spoken_text + k, sizeof(m->spoken_text) - k, "%s%s", k ? " " : "", quip);
}

// Pip adds WORDS to it, or else what PICK chooses.
static BoatRadioMessage report(
    const char *place, const char *words, float speed, float hour, unsigned pick)
{
    BoatRadioMessage m = { .channel = 16, .speaker = BOAT_RADIO_HELM };
    double wrapped = isfinite(hour) ? fmod(hour, 24) : 12;
    if (wrapped < 0)
        wrapped += 24;
    // Recover the clock tick before truncating to minutes. A float hour can land
    // just below the minute it represents (e.g. 12:01).
    unsigned local_tick = (unsigned)round(wrapped * BOAT_HOUR_TICKS);
    unsigned minutes = local_tick * 60 / BOAT_HOUR_TICKS % 1440;
    unsigned h = minutes / 60, min = minutes % 60;
    unsigned knots = (unsigned)roundf(fminf(999, fmaxf(0, speed * 1.94384449f)));
    const char *unit = knots == 1 ? "knot" : "knots";
    const char *opening = place ? "Welcome to " : "Here you go";
    snprintf(m.text, sizeof(m.text), "%s%.31s, skipper. %02u:%02u, %u %s.", opening,
        place ? place : "", h, min, knots, unit);

    char name[32], minute[32], speed_words[32], hour_words[32];
    speak_name(name, place ? place : "");
    snprintf(m.spoken_text, sizeof(m.spoken_text), "%s%s, skipper. It's %s%s%s %s Speed, %s %s.",
        opening, name, number(h % 12 ? h % 12 : 12, hour_words),
        min == 0       ? ""
            : min < 10 ? " oh "
                       : " ",
        min ? number(min, minute) : "", h < 12 ? "a.m." : "p.m.", number(knots, speed_words), unit);
    if (words)
        add(&m, words);
    else if (place)
        add(&m, boat_radio_arrival_quip(knots, h, pick));
    else if (pick % 2 == 0) // A joke at every reading would be one too many.
        add(&m, boat_radio_report_quip(knots, h, pick / 2));
    return m;
}

bool boat_radio_report(BoatRadio *radio, float speed_mps, float hour, double now)
{
    BoatRadioMessage m = report(NULL, NULL, speed_mps, hour, radio->reports);
    m.coalesce_key = BOAT_RADIO_PLACES + 1;
    m.priority = BOAT_RADIO_STORY;
    if (!boat_radio_enqueue(radio, &m, now))
        return false;
    ++radio->reports;
    return true;
}

void boat_radio_antics(BoatRadio *r, BoatMotionState motion, double now)
{
    if (now < r->previous)
        boat_radio_update(r, now);
    const bool over = motion == BOAT_CAPSIZED, up = motion == BOAT_AIRBORNE;
    BoatRadioMessage m = { .channel = 16, .speaker = BOAT_RADIO_HELM };
    if (over && !r->capsized) {
        add(&m, boat_radio_capsize_quip(r->antics));
        m.coalesce_key = BOAT_RADIO_PLACES + 2;
        m.priority = BOAT_RADIO_STORY;
        m.min_cooldown = 20;
    } else if (r->airborne && !up && !over && now - r->left_water >= BOAT_RADIO_LONG_JUMP) {
        add(&m, boat_radio_landing_quip(r->antics));
        m.coalesce_key = BOAT_RADIO_PLACES + 3;
        m.min_cooldown = 90;
    }
    if (up && !r->airborne)
        r->left_water = now;
    r->capsized = over;
    r->airborne = up;
    if (m.text[0] && boat_radio_enqueue(r, &m, now))
        ++r->antics;
}

void boat_radio_arrivals(BoatRadio *r, const BoatMapDescription *map, BoatVec2 position,
    float speed_mps, float hour, BoatStandings standings, double now)
{
    if (now < r->previous)
        boat_radio_update(r, now);
    const BoatGeneratedWorld *world = boat_generated_world(map);
    if (!world || !world->places)
        return;
    for (size_t i = 0; i < world->place_count && i < BOAT_RADIO_PLACES; ++i) {
        const BoatArchipelagoPlace *p = &world->places[i];
        if (!p->name || !p->name[0] || !(p->radius > 0))
            continue;
        // The atlas starts the boat facing home, up to 150 m out from its approach.
        float radius = p->radius;
        if (!i) {
            float launch = hypotf(world->spawn.x - p->position.x, world->spawn.y - p->position.y);
            if (launch <= 151)
                radius = fmaxf(radius, launch + 1);
        }
        float dx = position.x - p->position.x, dz = position.y - p->position.y;
        float d2 = dx * dx + dz * dz;
        uint32_t bit = UINT32_C(1) << i;
        if (d2 > (radius + 30) * (radius + 30))
            r->inside &= ~bit;
        if (!(r->inside & bit) && d2 <= radius * radius) {
            r->inside |= bit;
            const char *words = NULL;
            for (size_t k = 0; k < standings.count && !words; ++k)
                if (!strcmp(standings.places[k].name, p->name))
                    words = standings.places[k].radio;
            BoatRadioMessage m = report(p->name, words, speed_mps, hour, r->arrivals + (unsigned)i);
            m.coalesce_key = (unsigned)i + 1;
            m.min_cooldown = 60;
            if (boat_radio_enqueue(r, &m, now))
                ++r->arrivals;
        }
    }
}
