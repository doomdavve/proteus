// The letters that places have: which are printable, their small letters, and ids made of names.
#include "core/boat_text.h"

#include <stdio.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "text check failed at %d: %s\n", __LINE__, #condition);                \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static bool printable(const char *text, bool letters)
{
    return boat_text_printable(text, strlen(text), letters);
}

int main(void)
{
    CHECK(printable("Gone ~fishing", false) && !printable("a\n", true) && !printable("\x7f", true));
    CHECK(printable("SKJ\xc3\x86RVIK", true) && !printable("SKJ\xc3\x86RVIK", false));
    // Half a letter, one that is too long, and one of another alphabet.
    CHECK(!printable("NORDV\xc3", true) && !printable("\xc3G", true) && !printable("\x86", true));
    CHECK(!boat_text_printable("\xc3\x85", 1, true) && !printable("\xc4\x80", true));
    CHECK(boat_text_same("NORDV\xc3\x85G", "nordv\xc3\xa5g")
        && !boat_text_same("NORDVAG", "NORDV\xc3\x85G"));
    CHECK(
        !boat_text_same("VIK", "VIKA") && !boat_text_same("VIKA", "VIK") && boat_text_same("", ""));
    // Not letters: the signs for times and divided by.
    CHECK(!boat_text_same("\xc3\x97", "\xc3\xb7"));
    char id[12];
    CHECK(boat_text_id(id, sizeof(id), "SKJ\xc3\x86RVIK") == 8 && !strcmp(id, "skjarvik"));
    CHECK(boat_text_id(id, sizeof(id),
              "SJ\xc3\x98"
              "BOD")
            == 6
        && !strcmp(id, "sjobod"));
    CHECK(boat_text_id(id, 4, "B\xc3\x85TVIK") == 3 && !strcmp(id, "bat"));
    puts("text: letters, small letters and ids passed");
    return 0;
}
