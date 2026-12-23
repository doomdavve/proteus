-- A little boat: the game's default music, arranged from its original XM module.
-- XM note 49 is C4 (MIDI 60), so authored XM pitches become MIDI pitches +11.
-- Four rows are one beat; the melody starts at row4, behind the row0/1/2 arpeggio.
local chords = {
    { bass = 37, keys = { 53, 56, 58 } }, -- C6
    { bass = 44, keys = { 51, 56, 60 } }, -- G6
    { bass = 42, keys = { 53, 58, 61 } }, -- Fmaj7
    { bass = 37, keys = { 53, 56, 58 } }, -- C6
    { bass = 46, keys = { 53, 56, 61 } }, -- Am7
    { bass = 42, keys = { 54, 58, 63 } }, -- F6
    { bass = 39, keys = { 54, 58, 61 } }, -- Dm7
    { bass = 44, keys = { 51, 56, 60 } }, -- G
}
local melodies = {
    { 65, 68, 70, 68 }, { 63, 65, 68, 0 },
    { 65, 66, 70, 66 }, { 68, 65, 63, 0 },
    { 68, 70, 73, 70 }, { 66, 65, 61, 0 },
    { 66, 65, 63, 61 }, { 63, 68, 63, 0 },
}
local function arrange(open_water)
    local notes = {}
    local function add(row, rows, part, xm_note, velocity)
        notes[#notes + 1] = { tick = row * 24, duration = rows * 24,
            part = part, note = xm_note + 11, velocity = velocity }
    end
    for pattern = 0, 7 do
        for half = 0, 1 do
            local chord_index = (pattern * 2 + half) % 8 + 1
            local chord = chords[chord_index]
            local start = pattern * 64 + half * 32
            add(start, 16, "bass", chord.bass, 56)
            add(start + 16, 16, "bass", chord.bass + 7, 44)
            -- Harbour keeps every original arpeggio onset and pitch. Open water adds
            -- intervening rolls without moving a single melody note or changing harmony.
            local step = open_water and 4 or 8
            for row = 0, 31, step do
                for voice, pitch in ipairs(chord.keys) do
                    add(start + row + voice - 1, math.min(step, 512 - start - row - voice + 1), "arpeggio", pitch,
                        open_water and 40 or 44)
                end
            end
            local phrase = melodies[chord_index]
            if pattern >= 4 then
                phrase = { phrase[1], phrase[3], phrase[2], phrase[4] }
            end
            for j, pitch in ipairs(phrase) do
                if pitch ~= 0 then
                    -- A full beat behind the first rolled chord, then 1.5-beat steps.
                    add(start + 4 + (j - 1) * 6, 1, "melody", pitch, j == 1 and 56 or 48)
                end
            end
        end
    end
    -- The sampled original has no one-row note gates: a lead sample decays until the
    -- next lead onset (or its natural end). Preserve that articulation, including rests.
    local lead = {}
    for _, note in ipairs(notes) do
        if note.part == "melody" then lead[#lead + 1] = note end
    end
    for i, note in ipairs(lead) do
        note.duration = (lead[i + 1] and lead[i + 1].tick or 12288) - note.tick
    end
    return {
        id = open_water and "open-water" or "harbour",
        controls = {
            { part = "arpeggio", gain = 1, brightness = open_water and 0.90 or 1 },
            { part = "melody", gain = 1, brightness = 1 },
            { part = "bass", gain = 1, brightness = 1 },
        },
        notes = notes,
    }
end
return {
    free = { version = 1 },
    music = {
        version = 1, cue = "a-little-boat", bank = "instruments",
        tempo_milli_bpm = 84000, beats_per_bar = 4,
        ticks_per_quarter = 96, phrase_ticks = 12288, -- Original complete 32 bars.
        transition_ticks = 768, -- Two-bar harmonic grid for responsive mood switches.
        parts = {
            { id = "arpeggio", voice = "rounded-keys" },
            { id = "melody", voice = "humming-lead" },
            { id = "bass", voice = "round-bass" },
        },
        moods = { arrange(false), arrange(true) }, default_mood = "harbour",
    },
}
