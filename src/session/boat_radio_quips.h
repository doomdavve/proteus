#ifndef PROTEUS_BOAT_RADIO_QUIPS_H
#define PROTEUS_BOAT_RADIO_QUIPS_H

// What Pip adds to a call, in the voice of the film of a world being made: dry, brief and never
// about anyone. PICK chooses a line; the next number gives the next one. Plain ASCII sentences,
// at most BOAT_RADIO_QUIP characters, said as they are written.
enum { BOAT_RADIO_QUIP = 64 };

const char *boat_radio_arrival_quip(unsigned knots, unsigned hour, unsigned pick);
const char *boat_radio_report_quip(unsigned knots, unsigned hour, unsigned pick);
const char *boat_radio_capsize_quip(unsigned pick);
const char *boat_radio_landing_quip(unsigned pick);

#endif
