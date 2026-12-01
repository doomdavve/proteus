#ifndef PROTEUS_BOAT_MUSIC_PACKAGE_H
#define PROTEUS_BOAT_MUSIC_PACKAGE_H

// AM1/AM2/AM3 music package acquisition and Lua descriptor decoding. Pure data types, bank schema,
// canonical score, polyphony validation and SHA-256 identity live in boat_music_data.h.
#include "plugins/boat_music_data.h"

// Read-only native acquisition + bounded decode; transactional: OUT changes on success only.
BoatPluginStatus boat_music_package_read(
    const char *directory, BoatMusicPackage *out, BoatPluginDiagnostic *diagnostic);
// Caller-owned immutable bytes (AM1 standalone audition subset). No backend/audio/files involved.
BoatPluginStatus boat_music_package_decode(const BoatPluginBundle *bundle, const char *bank,
    size_t bank_size, BoatMusicPackage *out, BoatPluginDiagnostic *diagnostic);
// General plugin package decode for any already-parsed manifest with music.define granted (allows
// modules and any supported gameplay kind/capabilities).
BoatPluginStatus boat_music_package_decode_manifest(const BoatPluginManifest *manifest,
    const BoatPluginBundle *bundle, const char *bank, size_t bank_size, BoatMusicPackage *out,
    BoatPluginDiagnostic *diagnostic);

#endif
