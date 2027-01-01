#ifndef PROTEUS_BOAT_PLUGIN_WIRE_H
#define PROTEUS_BOAT_PLUGIN_WIRE_H

// PD1: one fieldwise, portable encoding for a fully decoded plugin definition. Producer and
// consumer come from one build, so the format needs no compatibility promise with older
// releases, only with itself. Byte arrays, not structs, cross the boundary: padding and native
// endianness never become content.
#include "plugins/boat_music_data.h"
#include "plugins/boat_plugin_decode.h"
#include "plugins/boat_plugin_revision.h"

// PSTD: PSTC plus music bank assets and validated music packages.
#define BOAT_PLUGIN_WIRE_VERSION 0x50535444u

typedef struct {
    BoatPluginKind kind;
    char manifest[BOAT_PLUGIN_MANIFEST_MAX];
    size_t manifest_size;
    BoatPluginManifest parsed; // Filled by decoding the manifest text.
    BoatPluginVoyageData voyage;
    BoatPluginRaceData race;
    BoatPluginFreeData free;
    BoatPluginCourseData course;
    BoatPluginMatchData match;
    char source[BOAT_PLUGIN_SOURCE_MAX];
    size_t source_size;
    bool has_music;
    BoatMusicPackage music;
    char asset[BOAT_PLUGIN_ASSET_BYTES_MAX];
    size_t asset_size;
} BoatPluginDecoded;

// Exact encoded size, or 0 if the decoded values are outside the wire's bounds.
size_t boat_plugin_wire_size(const BoatPluginDecoded *decoded);
bool boat_plugin_wire_encode(
    const BoatPluginDecoded *decoded, unsigned char *bytes, size_t capacity, size_t *size);
// Reject truncation, extra bytes, non-finite values, out-of-range counts and unknown enums. DECODED
// is overwritten without looking at it, and is the caller's to release after a success.
bool boat_plugin_wire_decode(const unsigned char *bytes, size_t size, BoatPluginDecoded *decoded,
    BoatPluginDiagnostic *diagnostic);
// Let go of the cast. The rest holds no references. NULL is allowed.
void boat_plugin_decoded_release(BoatPluginDecoded *decoded);
// Apply the full native schema checks to decoded values without opening a Lua VM.
bool boat_plugin_decoded_revision(const BoatPluginDecoded *decoded, BoatPluginRevision *revision,
    BoatPluginDiagnostic *diagnostic);

#endif
