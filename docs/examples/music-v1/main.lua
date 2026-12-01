-- Music v1 fixture for the standalone audition; game paths reject music.define/assets.
-- Both arrangements are generated from one motif, rather than recorded variants.
local motif = { 60, 64, 67, 69 }
local function arrange(urgent)
    local notes = {}
    for i, pitch in ipairs(motif) do
        local tick = (i - 1) * 384
        notes[#notes + 1] = {
            tick = tick, duration = urgent and 144 or 288,
            part = "melody", note = pitch, velocity = 80,
        }
        notes[#notes + 1] = {
            tick = tick, duration = 288, part = "bass",
            note = pitch - 24, velocity = 65,
        }
        if urgent then
            notes[#notes + 1] = {
                tick = tick + 192, duration = 96, part = "melody",
                note = pitch + 12, velocity = 72,
            }
        end
    end
    return {
        id = urgent and "open-water" or "harbour",
        controls = {
            { part = "melody", gain = 0.7, brightness = urgent and 0.75 or 0.2 },
            { part = "bass", gain = 0.5, brightness = urgent and 0.5 or 0.1 },
        },
        notes = notes,
    }
end
return {
    free = { version = 1 },
    music = {
        version = 1, cue = "harbour-theme", bank = "instruments",
        tempo_milli_bpm = 100000, beats_per_bar = 4,
        ticks_per_quarter = 96, phrase_ticks = 1536,
        transition_ticks = 384,
        parts = { { id = "melody", voice = "keys" }, { id = "bass", voice = "bass" } },
        moods = { arrange(false), arrange(true) }, default_mood = "harbour",
    },
}
