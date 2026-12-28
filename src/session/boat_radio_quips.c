#include "session/boat_radio_quips.h"

#define PICK(lines, pick) (lines)[(pick) % (sizeof(lines) / sizeof((lines)[0]))]

const char *boat_radio_arrival_quip(unsigned knots, unsigned hour, unsigned pick)
{
    static const char *const fast[] = { "Slow down, there is washing out.",
        "The jetty would like to stay where it is.", "The ducks have filed a complaint.",
        "They heard us coming. In the next village.", "Brakes are at the back. There are none." };
    static const char *const night[] = { "Everyone is asleep. Well, they were.",
        "Quietly now. The gulls have just gone down.", "One light is on. Somebody is baking.",
        "The harbour master is snoring. I can hear it." };
    static const char *const morning[]
        = { "The coffee is on. It is always on.", "Fresh buns, if we hurry. Do not hurry.",
              "The gulls have been up for hours.", "Somebody is already painting a fence." };
    static const char *const any[] = { "Smells of tar and coffee.", "Mind the gulls.",
        "Population: mostly sheep.", "They have been arguing about a fence since spring.",
        "Look busy, they are watching from the curtains.",
        "The flag is up. That means it is a day.", "I told them we were professionals.",
        "Do not mention the troll." };
    return knots >= 18              ? PICK(fast, pick)
        : hour >= 22 || hour < 5    ? PICK(night, pick)
        : hour < 9 && pick % 2 == 0 ? PICK(morning, pick / 2)
                                    : PICK(any, pick);
}

const char *boat_radio_report_quip(unsigned knots, unsigned hour, unsigned pick)
{
    static const char *const still[] = { "Excellent parking.", "We are winning at sitting.",
        "The scenery is doing all the work.", "Technically, this is fishing." };
    static const char *const fast[]
        = { "The coffee has left the cup.", "I am holding on to the antenna.",
              "My rivets are humming.", "This is faster than it says on the box." };
    static const char *const night[] = { "I can see nothing. It looks nice.",
        "The stars are all where I left them.", "Past my bedtime. I do not have one." };
    static const char *const any[]
        = { "Still wet out there.", "No sign of the troll.", "I counted the islands. Twice.",
              "North is where it was.", "A gull is following us. Act natural." };
    return knots == 0            ? PICK(still, pick)
        : knots >= 25            ? PICK(fast, pick)
        : hour >= 22 || hour < 5 ? PICK(night, pick)
                                 : PICK(any, pick);
}

const char *boat_radio_capsize_quip(unsigned pick)
{
    static const char *const lines[] = { "The sea is now on top. That is new.",
        "If anyone asks, we meant to do that.", "Good news, the bottom looks clean.",
        "I have fish in my speaker.", "Wrong way up, skipper. Common mistake." };
    return PICK(lines, pick);
}

const char *boat_radio_landing_quip(unsigned pick)
{
    static const char *const lines[] = { "We are a boat, skipper. Boats go on the water.",
        "Everybody still aboard? Good. That is me.", "The gulls gave that one a seven.",
        "I left my stomach up there. I do not have one.", "Please return your seat to the floor." };
    return PICK(lines, pick);
}
