#include "session/boat_radio_log.h"

#include "core/boat_clock.h"
#include "core/boat_math.h"
#include "core/boat_text.h"
#include "session/boat_radio_quips.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// The US voice knows no Norwegian. It spells out a word that starts or ends in a way that English
// does not, such as Gjestehavn, so those parts are written as they sound. Letters are Latin-1 here.
void boat_radio_speak(char *out, size_t size, const char *text)
{
    static const char *const sounds[][2] = { { "skj", "sh" }, { "sj", "sh" }, { "gj", "y" },
        { "havn", "hown" }, { "\xe5", "oa" }, { "\xe6", "ai" }, { "\xe4", "a" }, { "\xf8", "o" },
        { "\xf6", "o" }, { "\xfc", "u" }, { "\xe9", "e" } };
    enum { STARTS = 3, SOUNDS = sizeof(sounds) / sizeof(*sounds) }; // "Misjudge" stays.
    size_t n = 0;
    bool inside = false; // A word, of which the first letter alone may be a capital.
    while (*text) {
        size_t taken = 1;
        const char one[2] = { *text, 0 }, *sound = one;
        for (unsigned i = 0; i < SOUNDS; ++i) {
            const char *t = text, *part = sounds[i][0];
            while (*part && boat_text_small(&t) == (unsigned char)*part)
                ++part;
            if (!*part && !(inside && i < STARTS)) {
                sound = sounds[i][1];
                taken = (size_t)(t - text);
                break;
            }
        }
        const bool capital = (*text >= 'A' && *text <= 'Z')
            || ((unsigned char)*text == 0xc3 && (unsigned char)text[1] < 0xa0);
        for (; *sound; ++sound) {
            char c = *sound;
            if (c < 32 || c > 126)
                continue;
            const bool big = c >= 'A' && c <= 'Z', small = c >= 'a' && c <= 'z';
            if (big && inside)
                c = (char)(c + 'a' - 'A');
            else if (small && capital && !inside)
                c = (char)(c + 'A' - 'a');
            inside = big || small;
            if (n + 1 < size)
                out[n++] = c;
        }
        text += taken;
    }
    if (size)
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

// SAID: by the voice too, and not only in the caption.
static void add(BoatRadioMessage *m, const char *quip, bool said)
{
    size_t n = strlen(m->text), k = strlen(m->spoken_text);
    snprintf(m->text + n, sizeof(m->text) - n, "%s%s", n ? " " : "", quip);
    if (!said)
        return;
    if (k && k + 1 < sizeof(m->spoken_text))
        m->spoken_text[k++] = ' ';
    boat_radio_speak(m->spoken_text + k, sizeof(m->spoken_text) - k, quip);
}

// Pip adds WORDS to it, or else what PICK chooses. FOREIGN: the voice cannot read WORDS.
static BoatRadioMessage report(
    const char *place, const char *words, bool foreign, float speed, float hour, unsigned pick)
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

    char name[64], minute[32], speed_words[32], hour_words[32];
    boat_radio_speak(name, sizeof(name), place ? place : "");
    snprintf(m.spoken_text, sizeof(m.spoken_text), "%s%s, skipper. It's %s%s%s %s Speed, %s %s.",
        opening, name, number(h % 12 ? h % 12 : 12, hour_words),
        min == 0       ? ""
            : min < 10 ? " oh "
                       : " ",
        min ? number(min, minute) : "", h < 12 ? "a.m." : "p.m.", number(knots, speed_words), unit);
    if (words)
        add(&m, words, !foreign);
    else if (place)
        add(&m, boat_radio_arrival_quip(knots, h, pick), true);
    else if (pick % 2 == 0) // A joke at every reading would be one too many.
        add(&m, boat_radio_report_quip(knots, h, pick / 2), true);
    return m;
}

bool boat_radio_report(BoatRadio *radio, float speed_mps, float hour, double now)
{
    BoatRadioMessage m = report(NULL, NULL, false, speed_mps, hour, radio->reports);
    m.coalesce_key = BOAT_RADIO_PLACES + 1;
    m.priority = BOAT_RADIO_STORY;
    if (!boat_radio_enqueue(radio, &m, now))
        return false;
    ++radio->reports;
    return true;
}

bool boat_radio_say(BoatRadio *radio, const char *words, double now)
{
    BoatRadioMessage m = { .channel = 16,
        .speaker = BOAT_RADIO_HELM,
        .priority = BOAT_RADIO_STORY,
        .coalesce_key = BOAT_RADIO_PLACES + 4,
        .min_cooldown = 10,
        .silent = radio->foreign };
    add(&m, words, !radio->foreign);
    return boat_radio_enqueue(radio, &m, now);
}

bool boat_radio_answer(BoatRadio *r, const char *words, bool silent, double now)
{
    enum { KEY = BOAT_RADIO_PLACES + 5 };
    BoatRadioMessage m = { .channel = 16,
        .speaker = BOAT_RADIO_HELM,
        .priority = BOAT_RADIO_URGENT,
        .coalesce_key = KEY,
        .silent = silent };
    add(&m, words, !silent);
    for (unsigned i = 0; i < r->count; ++i)
        if (r->pending[i].coalesce_key == KEY) {
            --r->count;
            memmove(r->pending + i, r->pending + i + 1, (r->count - i) * sizeof(r->pending[0]));
            break;
        }
    if (r->active && r->current.coalesce_key == KEY)
        r->until = now;
    return boat_radio_enqueue(r, &m, now);
}

void boat_radio_antics(BoatRadio *r, BoatMotionState motion, double now)
{
    if (now < r->previous)
        boat_radio_update(r, now);
    const bool over = motion == BOAT_CAPSIZED, up = motion == BOAT_AIRBORNE;
    BoatRadioMessage m = { .channel = 16, .speaker = BOAT_RADIO_HELM };
    if (over && !r->capsized) {
        add(&m, boat_radio_capsize_quip(r->antics), true);
        m.coalesce_key = BOAT_RADIO_PLACES + 2;
        m.priority = BOAT_RADIO_STORY;
        m.min_cooldown = 20;
    } else if (r->airborne && !up && !over && now - r->left_water >= BOAT_RADIO_LONG_JUMP) {
        add(&m, boat_radio_landing_quip(r->antics), true);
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

// How far out the approach of place I of WORLD reaches, or 0 when it has none.
static float approach(const BoatGeneratedWorld *world, size_t i)
{
    const BoatArchipelagoPlace *p = &world->places[i];
    if (!p->name || !p->name[0] || !(p->radius > 0))
        return 0;
    // The atlas starts the boat facing home, up to 150 m out from its approach.
    float launch = hypotf(world->spawn.x - p->position.x, world->spawn.y - p->position.y);
    return !i && launch <= 151 ? fmaxf(p->radius, launch + 1) : p->radius;
}

void boat_radio_begin(BoatRadio *r, const BoatMapDescription *map, BoatVec2 position)
{
    const BoatGeneratedWorld *world = boat_generated_world(map);
    for (size_t i = 0; world && world->places && i < world->place_count && i < BOAT_RADIO_PLACES;
        ++i) {
        const float radius = approach(world, i);
        if (radius > 0 && boat_vec2_dist(position, world->places[i].position) <= radius)
            r->inside |= UINT32_C(1) << i;
    }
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
        const float radius = approach(world, i);
        if (!(radius > 0))
            continue;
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
            BoatRadioMessage m
                = report(p->name, words, r->foreign, speed_mps, hour, r->arrivals + (unsigned)i);
            m.coalesce_key = (unsigned)i + 1;
            m.min_cooldown = 60;
            if (boat_radio_enqueue(r, &m, now))
                ++r->arrivals;
        }
    }
}
