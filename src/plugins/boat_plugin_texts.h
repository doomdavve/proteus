#ifndef PROTEUS_BOAT_PLUGIN_TEXTS_H
#define PROTEUS_BOAT_PLUGIN_TEXTS_H

// The lines of a package in the languages of its manifest: texts/en.txt, texts/sv.txt and so on.
// docs/PLUGIN_API.md, "Texts and languages", owns the format. Data only: no Lua and no files.
#include "plugins/boat_plugin.h"

#define BOAT_PLUGIN_TEXTS_BYTES (256u * 1024) // One language's file.
#define BOAT_PLUGIN_TEXT_NAME 64 // With the terminator.
#define BOAT_PLUGIN_TEXT_LINE 256 // The longest line, with the terminator.

typedef struct BoatPluginTexts BoatPluginTexts; // Immutable and reference-counted.

// One language's file, borrowed.
typedef struct {
    const char *language;
    const char *bytes;
    size_t size;
} BoatPluginTextFile;

// The package's lines in OTHER, and in FIRST where OTHER has none. OTHER may be NULL. Both are
// checked whole, and OTHER against FIRST. NULL with DIAGNOSTIC when something is wrong.
BoatPluginTexts *boat_plugin_texts_create(const BoatPluginTextFile *first,
    const BoatPluginTextFile *other, BoatPluginDiagnostic *diagnostic);
void boat_plugin_texts_retain(BoatPluginTexts *texts); // NULL is allowed.
void boat_plugin_texts_release(BoatPluginTexts *texts);
// OTHER's, or FIRST's without one.
const char *boat_plugin_texts_language(const BoatPluginTexts *texts);
// The line NAME, or with ORIGINAL the first language's, or NULL.
const char *boat_plugin_texts_line(const BoatPluginTexts *texts, const char *name, bool original);
// Lines of the first language, and those that the other one lacks.
unsigned boat_plugin_texts_count(const BoatPluginTexts *texts, unsigned *missing);

#endif
