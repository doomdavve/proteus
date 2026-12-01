-- Night Harbour: D Dorian adaptive composition at 72 BPM (8 bars, 1-bar transition grid).
-- Demonstrates a completely different key, tempo, synth bank, and arrangement without C edits.

local progression = {
    { bass = 38, fifth = 45, pad = { 53, 57, 60 }, arp = { 53, 57, 60, 64 } }, -- Dm9
    { bass = 45, fifth = 52, pad = { 53, 57, 64 }, arp = { 57, 60, 64, 62 } }, -- Dm9/A
    { bass = 43, fifth = 50, pad = { 53, 59, 62 }, arp = { 53, 59, 62, 64 } }, -- G13
    { bass = 38, fifth = 45, pad = { 53, 59, 67 }, arp = { 59, 62, 67, 65 } }, -- G7/D
    { bass = 36, fifth = 43, pad = { 52, 55, 59 }, arp = { 52, 55, 59, 62 } }, -- Cmaj7
    { bass = 43, fifth = 50, pad = { 55, 59, 64 }, arp = { 55, 59, 64, 62 } }, -- Cmaj7/G
    { bass = 40, fifth = 47, pad = { 55, 59, 62 }, arp = { 55, 59, 62, 67 } }, -- Em7
    { bass = 45, fifth = 52, pad = { 55, 60, 64 }, arp = { 60, 64, 67, 62 } }, -- Am7
}

-- Each motif entry is { offset_ticks, duration_ticks, midi_note, velocity } within one 384-tick bar.
local harbour_melody = {
    { { 96, 120, 69, 76 }, { 240, 72, 67, 66 } },
    { { 48, 96, 65, 74 }, { 192, 120, 64, 68 } },
    { { 96, 120, 71, 78 }, { 240, 72, 69, 68 } },
    { { 48, 168, 67, 74 } },
    { { 96, 120, 64, 74 }, { 240, 72, 67, 66 } },
    { { 48, 96, 72, 80 }, { 192, 120, 71, 70 } },
    { { 96, 120, 67, 74 }, { 240, 72, 64, 66 } },
    { { 48, 192, 62, 72 } },
}

local open_water_melody = {
    { { 0, 72, 69, 88 }, { 96, 72, 72, 92 }, { 192, 96, 74, 96 } },
    { { 0, 72, 72, 86 }, { 144, 72, 69, 84 }, { 240, 72, 67, 82 } },
    { { 0, 72, 71, 90 }, { 96, 72, 74, 94 }, { 192, 96, 76, 98 } },
    { { 0, 72, 74, 88 }, { 144, 72, 71, 86 }, { 240, 72, 67, 84 } },
    { { 0, 72, 72, 90 }, { 96, 72, 76, 94 }, { 192, 96, 79, 98 } },
    { { 0, 72, 76, 88 }, { 144, 72, 74, 86 }, { 240, 72, 72, 84 } },
    { { 0, 72, 71, 88 }, { 96, 72, 74, 92 }, { 192, 96, 76, 94 } },
    { { 0, 72, 72, 88 }, { 144, 72, 69, 84 }, { 240, 72, 64, 82 } },
}

local function build_mood(open_water)
    local notes = {}
    local function push(tick, duration, part, pitch, velocity)
        notes[#notes + 1] = {
            tick = tick,
            duration = duration,
            part = part,
            note = pitch,
            velocity = velocity,
        }
    end

    for bar = 0, 7 do
        local ch = progression[bar + 1]
        local bar_tick = bar * 384

        -- Harmonic bell-pad: sustained 3-note chord in harbour, 2-note rhythmic pulse in open-water.
        if open_water then
            push(bar_tick, 144, "bell-pad", ch.pad[1], 78)
            push(bar_tick, 144, "bell-pad", ch.pad[3], 78)
            push(bar_tick + 192, 120, "bell-pad", ch.pad[1], 68)
            push(bar_tick + 192, 120, "bell-pad", ch.pad[3], 68)
        else
            for _, pitch in ipairs(ch.pad) do
                push(bar_tick, 288, "bell-pad", pitch, 66)
            end
        end

        -- Deep bass: half-note anchor in harbour, driving octave eighth-note pulse in open-water.
        if open_water then
            for step = 0, 6 do
                local pitch = (step % 2 == 0) and ch.bass or (ch.bass + 12)
                local vel = (step % 2 == 0) and 92 or 76
                push(bar_tick + step * 48, 32, "deep-bass", pitch, vel)
            end
        else
            push(bar_tick, 144, "deep-bass", ch.bass, 78)
            push(bar_tick + 192, 120, "deep-bass", ch.fifth, 62)
        end

        -- Glass arpeggio: gentle quarter ripples in harbour, 8-step ostinato in open-water.
        if open_water then
            for step = 0, 7 do
                local idx = (step < 4) and (step + 1) or (8 - step)
                local vel = (step % 2 == 0) and 74 or 62
                push(bar_tick + step * 48, 24, "glass-arp", ch.arp[idx], vel)
            end
        else
            for step = 0, 3 do
                push(bar_tick + step * 96 + 24, 44, "glass-arp", ch.arp[step + 1], 58)
            end
        end

        -- Lead voice: lyrical D Dorian phrasing in harbour, brighter active line in open-water.
        local phrase = open_water and open_water_melody[bar + 1] or harbour_melody[bar + 1]
        for _, item in ipairs(phrase) do
            push(bar_tick + item[1], item[2], "night-lead", item[3], item[4])
        end
    end

    return {
        id = open_water and "open-water" or "harbour",
        controls = {
            { part = "bell-pad", gain = open_water and 0.72 or 0.56, brightness = open_water and 0.64 or 0.34 },
            { part = "glass-arp", gain = open_water and 0.68 or 0.42, brightness = open_water and 0.78 or 0.38 },
            { part = "night-lead", gain = open_water and 0.84 or 0.62, brightness = open_water and 0.84 or 0.42 },
            { part = "deep-bass", gain = open_water and 0.86 or 0.66, brightness = open_water and 0.62 or 0.24 },
        },
        notes = notes,
    }
end

return {
    free = { version = 1 },
    music = {
        version = 1,
        cue = "night-harbour",
        bank = "instruments",
        tempo_milli_bpm = 72000,
        beats_per_bar = 4,
        ticks_per_quarter = 96,
        phrase_ticks = 3072,
        transition_ticks = 384,
        parts = {
            { id = "bell-pad", voice = "bell-pad" },
            { id = "glass-arp", voice = "glass-arp" },
            { id = "night-lead", voice = "night-lead" },
            { id = "deep-bass", voice = "deep-bass" },
        },
        moods = { build_mood(false), build_mood(true) },
        default_mood = "harbour",
    },
}
