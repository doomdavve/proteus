-- Night Harbour: dark G minor nocturnal adaptive composition (8 bars, 1-bar transition grid).
-- Uses the 72 BPM host tick grid (384 ticks = 3.333 s per bar) subdivided into a slow 6/8
-- maritime swell (64-tick eighth-notes = 108 pulses/min, ~54 BPM quarter / 36 BPM swell feel),
-- breathing slowly and heavily between fogbound stillness (harbour) and brooding open-sea
-- momentum (open-water) over one shared dark harmonic skeleton and melodic motif.

-- 8-bar all-minor G Aeolian / Phrygian-shadowed progression (zero bright major-9 lift):
--   Sentence 1 (bars 1-4): Gm -> Gm/F -> Cm/Eb -> Dm       (descending lament bass G-F-Eb-D)
--   Sentence 2 (bars 5-8): Cm -> Fm -> Cm/Eb -> Dm         (deep C2 trough, dark Phrygian Fm Ab->G)
-- Registers are deeply grounded and cleanly separated:
--   deep-bass  : C2..C3 (MIDI 36..48)
--   dark-pad   : C3..D4 (MIDI 48..62)
--   water-arp  : C3..Eb4 (MIDI 48..63)
--   night-lead : C4..C5 (MIDI 60..72)
local progression = {
    { -- Bar 1: Gm
        bass = 43, bass_alt = 46, bass_pass = 41, -- G2, Bb2, F2 -> F2
        pad_calm = { 50, 55, 58 }, -- D3, G3, Bb3
        pad_open = { 50, 58, 62 }, -- D3, Bb3, D4
        arp = { 50, 55, 58, 62 },  -- D3, G3, Bb3, D4
    },
    { -- Bar 2: Gm/F (dark descending bass under static minor)
        bass = 41, bass_alt = 48, bass_pass = 41, -- F2, C3, F2 -> Eb2
        pad_calm = { 50, 55, 58 }, -- D3, G3, Bb3
        pad_open = { 50, 55, 58 }, -- D3, G3, Bb3
        arp = { 50, 53, 58, 62 },  -- D3, F3, Bb3, D4
    },
    { -- Bar 3: Cm/Eb (shadowed first-inversion minor, replaces bright Ebmaj9)
        bass = 39, bass_alt = 46, bass_pass = 41, -- Eb2, Bb2, F2 -> D2
        pad_calm = { 51, 55, 60 }, -- Eb3, G3, C4
        pad_open = { 51, 55, 60 }, -- Eb3, G3, C4
        arp = { 51, 55, 60, 63 },  -- Eb3, G3, C4, Eb4
    },
    { -- Bar 4: Dm (stark dark minor cadence)
        bass = 38, bass_alt = 45, bass_pass = 38, -- D2, A2, D2 -> C2
        pad_calm = { 50, 53, 57 }, -- D3, F3, A3
        pad_open = { 50, 57, 62 }, -- D3, A3, D4
        arp = { 50, 53, 57, 62 },  -- D3, F3, A3, D4
    },
    { -- Bar 5: Cm (deepest C2 trough)
        bass = 36, bass_alt = 43, bass_pass = 39, -- C2, G2, Eb2 -> F2
        pad_calm = { 51, 55, 60 }, -- Eb3, G3, C4
        pad_open = { 48, 55, 60 }, -- C3, G3, C4
        arp = { 48, 55, 60, 63 },  -- C3, G3, C4, Eb4
    },
    { -- Bar 6: Fm (Phrygian-shadowed minor crest with Ab)
        bass = 41, bass_alt = 48, bass_pass = 41, -- F2, C3, F2 -> Eb2
        pad_calm = { 48, 53, 56 }, -- C3, F3, Ab3
        pad_open = { 53, 56, 60 }, -- F3, Ab3, C4
        arp = { 48, 53, 56, 60 },  -- C3, F3, Ab3, C4
    },
    { -- Bar 7: Cm/Eb (Phrygian sigh Ab->G into shadowed lament)
        bass = 39, bass_alt = 46, bass_pass = 41, -- Eb2, Bb2, F2 -> D2
        pad_calm = { 51, 55, 60 }, -- Eb3, G3, C4
        pad_open = { 51, 55, 60 }, -- Eb3, G3, C4
        arp = { 51, 55, 60, 63 },  -- Eb3, G3, C4, Eb4
    },
    { -- Bar 8: Dm (hushed dark resolution back to Gm)
        bass = 38, bass_alt = 45, bass_pass = 41, -- D2, A2, F2 -> G2
        pad_calm = { 50, 53, 57 }, -- D3, F3, A3
        pad_open = { 50, 53, 57 }, -- D3, F3, A3
        arp = { 50, 53, 57, 60 },  -- D3, F3, A3, C4
    },
}

-- Shared 8-bar nocturnal motif in brooding low-mid register (C4..C5):
--   { offset_ticks, duration_ticks, midi_note, velocity } per 384-tick (6/8) bar.
-- Harbour uses sparse, unhurried gates with deep nocturnal silence between phrases.
local harbour_melody = {
    { { 64, 72, 62, 54 }, { 192, 84, 67, 62 }, { 320, 52, 65, 50 } }, -- D4 -> G4 -> F4
    { { 64, 72, 67, 56 }, { 192, 96, 70, 64 } },                      -- G4 -> Bb4 (breathe)
    { { 64, 72, 67, 58 }, { 192, 72, 63, 54 }, { 288, 68, 60, 48 } }, -- G4 -> Eb4 -> C4
    { { 64, 84, 65, 56 }, { 192, 108, 62, 48 } },                     -- F4 -> D4 (rest)
    { { 64, 72, 67, 60 }, { 192, 88, 72, 68 }, { 320, 52, 70, 56 } }, -- G4 -> C5 -> Bb4
    { { 64, 92, 68, 70 }, { 192, 84, 72, 72 }, { 320, 52, 68, 58 } }, -- Ab4 -> C5 -> Ab4 (crest)
    { { 64, 84, 67, 62 }, { 192, 72, 63, 54 }, { 288, 68, 60, 48 } }, -- G4 -> Eb4 -> C4
    { { 64, 72, 65, 52 }, { 192, 108, 62, 44 } },                     -- F4 -> D4 (settle)
}

-- Open-water transforms the exact same motif into singing dark legato with weighted pickups
-- and brooding dynamic swells peaking across bars 5-6 (C5 and Phrygian Ab4).
local open_water_melody = {
    { { 0, 56, 62, 68 }, { 64, 112, 67, 82 }, { 192, 116, 65, 76 }, { 320, 56, 62, 68 } },
    { { 0, 56, 65, 72 }, { 64, 112, 67, 84 }, { 192, 116, 70, 90 }, { 320, 56, 67, 74 } },
    { { 0, 112, 67, 84 }, { 128, 56, 65, 72 }, { 192, 112, 63, 80 }, { 320, 56, 60, 70 } },
    { { 0, 168, 65, 82 }, { 192, 148, 62, 74 } },
    { { 0, 56, 63, 74 }, { 64, 112, 67, 88 }, { 192, 116, 72, 98 }, { 320, 56, 70, 84 } },
    { { 0, 116, 68, 96 }, { 128, 56, 70, 84 }, { 192, 116, 72, 104 }, { 320, 56, 68, 86 } },
    { { 0, 116, 67, 92 }, { 128, 56, 65, 78 }, { 192, 116, 63, 84 }, { 320, 56, 60, 74 } },
    { { 0, 168, 65, 80 }, { 192, 144, 62, 70 } },
}

-- Slow dynamic ebb and flow peaking across the dark trough/Phrygian crest (bars 5-6).
local bar_dynamics = { 0.90, 0.88, 0.94, 0.84, 1.00, 1.08, 0.96, 0.86 }

local function scale_vel(v, factor)
    local out = math.floor(v * factor + 0.5)
    if out < 1 then return 1 end
    if out > 127 then return 127 end
    return out
end

-- Rolling slow 6/8 dark-water ostinato across six 64-tick steps (0..5 = 0.556 s/step).
local open_arp_order = { 1, 2, 3, 4, 3, 2 }
local open_arp_vels  = { 76, 52, 60, 74, 58, 50 }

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
        local dyn = bar_dynamics[bar + 1]

        -- Dark analog pad: slow staggered 3-note bloom releasing cleanly before the next barline
        -- (latest onset 48 ticks + 180..204 dur = 1.98..2.19 s + 1.15 s release <= 3.34 s).
        local pad_notes = open_water and ch.pad_open or ch.pad_calm
        local pad_base_vel = open_water and 78 or 58
        for idx, pitch in ipairs(pad_notes) do
            local stagger = (idx - 1) * (open_water and 20 or 24)
            local voice_tilt = (idx == 3) and 0.86 or 1.0
            push(bar_tick + stagger, open_water and 200 or 180, "dark-pad", pitch,
                scale_vel(pad_base_vel * voice_tilt, dyn))
        end

        -- Deep bass:
        --   harbour    : slow, lingering dark root anchor with hushed cadence turns
        --   open-water : heavy, weighted 6/8 nocturnal ocean-swell pulse (4 strokes/bar)
        if open_water then
            push(bar_tick + 0,   96, "deep-bass", ch.bass,      scale_vel(108, dyn))
            push(bar_tick + 128, 44, "deep-bass", ch.bass,      scale_vel(64,  dyn))
            push(bar_tick + 192, 92, "deep-bass", ch.bass_alt,  scale_vel(92,  dyn))
            push(bar_tick + 320, 48, "deep-bass", ch.bass_pass, scale_vel(74,  dyn))
        else
            push(bar_tick, 264, "deep-bass", ch.bass, scale_vel(86, dyn))
            if bar == 3 or bar == 5 or bar == 7 then
                push(bar_tick + 256, 64, "deep-bass", ch.bass_alt, scale_vel(54, dyn))
            end
        end

        -- Water arpeggio (short gates on the host's generated boating keys):
        --   harbour    : ultra-sparse 2-3 slow droplets per bar (~1.1 s spacing)
        --   open-water : rolling slow 6/8 wave ostinato (6 steps/bar, 0.556 s/step)
        if open_water then
            for step = 0, 5 do
                local pitch = ch.arp[open_arp_order[step + 1]]
                push(bar_tick + step * 64, 28, "water-arp", pitch,
                    scale_vel(open_arp_vels[step + 1], dyn))
            end
        else
            local calm_steps = (bar % 2 == 0)
                and { { 64, 1, 52 }, { 192, 3, 56 }, { 320, 2, 46 } }
                or  { { 128, 2, 50 }, { 256, 4, 54 } }
            for _, item in ipairs(calm_steps) do
                push(bar_tick + item[1], 28, "water-arp", ch.arp[item[2]],
                    scale_vel(item[3], dyn))
            end
        end

        -- Brooding low-register nocturnal lead voice.
        local phrase = open_water and open_water_melody[bar + 1] or harbour_melody[bar + 1]
        for _, item in ipairs(phrase) do
            push(bar_tick + item[1], item[2], "night-lead", item[3], item[4])
        end
    end

    return {
        id = open_water and "open-water" or "harbour",
        controls = {
            { part = "dark-pad",   gain = open_water and 0.38 or 0.32, brightness = open_water and 0.14 or 0.02 },
            { part = "water-arp",  gain = open_water and 0.84 or 0.73, brightness = open_water and 0.52 or 0.40 },
            { part = "night-lead", gain = open_water and 0.43 or 0.39, brightness = open_water and 0.22 or 0.12 },
            { part = "deep-bass",  gain = open_water and 0.96 or 0.86, brightness = open_water and 0.30 or 0.23 },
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
            { id = "dark-pad",   voice = "dark-pad" },
            { id = "water-arp",  voice = "water-arp" },
            { id = "night-lead", voice = "night-lead" },
            { id = "deep-bass",  voice = "deep-bass" },
        },
        moods = { build_mood(false), build_mood(true) },
        default_mood = "harbour",
    },
}
