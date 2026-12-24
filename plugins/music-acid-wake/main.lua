-- Acid Wake: the original 132 BPM D-minor techno loop, arranged from its XM module.
-- The XM was 16 patterns of 4 bars. A cue holds at most 32 bars, so each mood plays 8 of those
-- patterns in their original order: harbour takes the intro, breakdown and outro, open water
-- the build, and race the peak. pattern() keeps the original grid; one row is a sixteenth.
local ROW = 24
local BAR = 16 * ROW
local PHRASE = 32 * BAR

-- The two 16-step lines. 0 is a rest; the second line answers in odd bars of patterns 4-15.
local lines = {
    { 38, 38, 50, 38, 0, 41, 38, 45, 38, 0, 50, 48, 38, 41, 45, 38 },
    { 38, 0, 38, 50, 41, 38, 45, 48, 0, 38, 50, 53, 45, 41, 38, 50 },
}
-- Steps count from 0. Accents play on their own, brighter part, as a 303's accent opens the
-- filter. A slide step holds its full length so that it runs into the next note.
local accents = { [0] = true, [3] = true, [6] = true, [10] = true, [14] = true }
local slides = { [2] = true, [6] = true, [10] = true, [14] = true }

local function set(...)
    local out = {}
    for _, value in ipairs({ ... }) do out[value] = true end
    return out
end
local quiet = set(0, 8) -- No clap, and acid in odd bars only.
local busy = set(3, 4, 5, 6, 7, 10, 11, 12, 13) -- Sixteenth and open hats.
local fills = set(5, 7, 11, 13)
local stabs = set(4, 8, 10, 12)
local ninth = { 50, 53, 57, 64 } -- Dm9: D3 F3 A3 E4.

local function arrange(id, patterns, controls)
    local notes = {}
    local function add(tick, duration, part, note, velocity)
        notes[#notes + 1] = { tick = tick, duration = duration, part = part, note = note,
            velocity = velocity }
    end
    local function acid(start, line, breakdown)
        for step = 0, 15 do
            local note = line[step + 1]
            if note ~= 0 then
                local accent = accents[step]
                local gate = slides[step] and ROW or 14
                local velocity = accent and 112 or 81
                if breakdown then velocity = velocity * 19 // 32 end
                add(start + step * ROW, gate, accent and "accent" or "acid", note, velocity)
                -- The echo follows three rows later and wraps with the loop.
                add((start + (step + 3) * ROW) % PHRASE, gate, "echo", note,
                    breakdown and 52 or 38)
            end
        end
    end
    local function pattern(index, first)
        for bar = 0, 3 do
            local start = first + bar * BAR
            local breakdown = index == 8 or (index == 9 and bar < 2)
            local function put(row, part, note, velocity)
                add(start + row * ROW, 12, part, note, velocity)
            end
            if not breakdown then
                for row = 0, 12, 4 do put(row, "kick", 48, 112) end
            end
            local roll = index == 9 and bar == 3
            if roll then -- The snare-roll build back out of the breakdown.
                for row = 0, 14, 2 do put(row, "clap", 79, 44 + row * 3) end
            elseif not quiet[index] and not (index == 15 and bar >= 2) then
                for row = 4, 12, 8 do put(row, "clap", 79, breakdown and 45 or 84) end
            end
            for row = 2, 14, 4 do put(row, "hat", 66, breakdown and 45 or 95) end
            if busy[index] then
                for row = 3, 15, 4 do put(row, "hat", 66, 45) end
                for row = 2, 10, 8 do put(row, "open-hat", 64, 90) end
            end
            if fills[index] and bar == 3 then
                for _, row in ipairs({ 10, 13, 14, 15 }) do
                    put(row, "hat", 54, 65 + row % 3 * 15)
                end
            end
            if not quiet[index] or bar % 2 == 1 then
                acid(start, lines[index >= 4 and bar % 2 == 1 and 2 or 1], breakdown)
            end
            if stabs[index] and bar % 2 == 0 then
                for _, note in ipairs(ninth) do
                    add(start + 2 * ROW, ROW, "stab", note, index == 8 and 100 or 68)
                end
            end
        end
    end
    for slot, index in ipairs(patterns) do pattern(index, (slot - 1) * 4 * BAR) end
    return { id = id, controls = controls, notes = notes }
end

-- The filter opens from mood to mood, as the original's four brightness levels did.
local function mix(acid, accent, echo)
    return {
        { part = "kick", gain = 0.65, brightness = 0.80 },
        { part = "clap", gain = 0.40, brightness = 1.00 },
        { part = "hat", gain = 0.44, brightness = 0.95 },
        { part = "open-hat", gain = 0.42, brightness = 1.00 },
        { part = "acid", gain = 0.70, brightness = acid },
        { part = "accent", gain = 0.80, brightness = accent },
        { part = "echo", gain = 0.48, brightness = echo },
        { part = "stab", gain = 0.11, brightness = 0.60 },
    }
end

return {
    free = { version = 1 },
    music = {
        version = 1, cue = "acid-wake", bank = "instruments",
        tempo_milli_bpm = 132000, beats_per_bar = 4,
        ticks_per_quarter = 96, phrase_ticks = PHRASE,
        transition_ticks = BAR,
        parts = {
            { id = "kick", voice = "river-kick" },
            { id = "clap", voice = "warehouse-clap" },
            { id = "hat", voice = "closed-hat" },
            { id = "open-hat", voice = "open-hat" },
            { id = "acid", voice = "acid-line" },
            { id = "accent", voice = "acid-accent" },
            { id = "echo", voice = "acid-echo" },
            { id = "stab", voice = "minor-ninth" },
        },
        moods = {
            arrange("harbour", { 0, 1, 2, 8, 8, 9, 14, 15 }, mix(0.36, 0.52, 0.32)),
            arrange("open-water", { 1, 2, 3, 4, 9, 10, 13, 14 }, mix(0.60, 0.76, 0.50)),
            arrange("race", { 4, 5, 6, 7, 10, 11, 12, 13 }, mix(0.85, 1.00, 0.70)),
        },
        default_mood = "harbour",
    },
}
