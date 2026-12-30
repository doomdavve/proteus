#ifndef PROTEUS_WAKE_LANGUAGE_H
#define PROTEUS_WAKE_LANGUAGE_H

// What the people of the villages speak: a language that their package has texts for
// (docs/PLUGIN_API.md, "Texts and languages"). The rest of the game is in English.
#include <stdbool.h>
#include <string.h>

enum { WAKE_LANGUAGE_ENGLISH, WAKE_LANGUAGE_SWEDISH, WAKE_LANGUAGE_COUNT };

typedef struct {
    const char *id, *label;
} WakeLanguage;

static inline const WakeLanguage *wake_language(unsigned language)
{
    static const WakeLanguage languages[WAKE_LANGUAGE_COUNT]
        = { { "en", "ENGLISH" }, { "sv", "SVENSKA" } };
    return &languages[language < WAKE_LANGUAGE_COUNT ? language : WAKE_LANGUAGE_ENGLISH];
}

// False, changing nothing, for an ID that is none of them.
static inline bool wake_language_parse(const char *id, unsigned *language)
{
    for (unsigned i = 0; i < WAKE_LANGUAGE_COUNT; ++i)
        if (!strcmp(id, wake_language(i)->id)) {
            *language = i;
            return true;
        }
    return false;
}

#endif
