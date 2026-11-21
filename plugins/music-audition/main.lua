-- River Glass: one four-bar idea, arranged at load time into two moods.
-- A fixed local seed affects only quiet answering-note velocities.
local seed = 173
local function gentle_velocity(base)
    seed = (seed * 75 + 74) % 65521
    return base + seed % 5
end

-- E-G-A is the identifying rise. The last C anticipates the loop's return to C.
local motif = {
    { 64, 67, 69, 67 },
    { 64, 62, 60, 64 },
    { 65, 69, 67, 64 },
    { 62, 64, 62, 60 },
}
local harbour_harmony = {
    { root = 48, chord = { 52, 55, 57 } }, -- C6
    { root = 45, chord = { 48, 52, 55 } }, -- Am7
    { root = 41, chord = { 52, 57, 60 } }, -- Fmaj7
    { root = 43, chord = { 53, 59, 62 } }, -- G7
}
local open_harmony = {
    { root = 48, chord = { 52, 55, 59 } }, -- Cmaj7
    { root = 48, chord = { 52, 55, 59 } }, -- Keep the second bar in a brighter C colour.
    { root = 41, chord = { 57, 60, 62 } }, -- F6
    { root = 43, chord = { 57, 62, 67 } }, -- Gsus2; the motif carries the way home.
}
local function arrange(open_water)
    local notes = {}
    local function add(tick, duration, part, note, velocity)
        notes[#notes + 1] = {
            tick = tick, duration = duration, part = part, note = note, velocity = velocity,
        }
    end
    local harmony = open_water and open_harmony or harbour_harmony
    for bar = 1, 4 do
        local start = (bar - 1) * 384
        local cell = motif[bar]
        if open_water then
            -- The full motif moves in quarters, with shorter gates and a light pickup.
            for beat = 1, 4 do
                local gate = beat % 2 == 0 and 66 or 78
                add(start + (beat - 1) * 96, gate, "melody", cell[beat], 77)
            end
        else
            -- The same first three notes breathe; the final cell includes its resolving C.
            add(start, 120, "melody", cell[1], 73)
            add(start + 144, 72, "melody", cell[2], 70)
            add(start + 240, 96, "melody", cell[3], 73)
            if bar == 4 then
                add(start + 336, 48, "melody", cell[4], 67)
            end
        end
        local chord = harmony[bar].chord
        for _, pitch in ipairs(chord) do
            if open_water then
                -- Rearticulated harmony changes the feel without adding a drum layer.
                add(start, 96, "harmony", pitch, 57)
                add(start + 192, 96, "harmony", pitch, 54)
            else
                add(start, 288, "harmony", pitch, 57)
            end
        end
        if open_water then
            add(start, 132, "bass", harmony[bar].root, 78)
            add(start + 192, 96, "bass", harmony[bar].root + 7, 66)
            add(start + 48, 48, "answer", chord[2] + 12, gentle_velocity(48))
            add(start + 240, 48, "answer", chord[3] + 12, gentle_velocity(45))
        else
            add(start, 288, "bass", harmony[bar].root, 72)
            if bar == 2 or bar == 4 then
                add(start + 288, 48, "answer", cell[3] + 12, gentle_velocity(45))
            end
        end
    end
    return {
        id = open_water and "open-water" or "harbour",
        controls = {
            { part = "melody", gain = 0.68, brightness = open_water and 0.55 or 0.30 },
            { part = "harmony", gain = 0.37, brightness = open_water and 0.34 or 0.12 },
            { part = "bass", gain = 0.55, brightness = open_water and 0.30 or 0.15 },
            { part = "answer", gain = 0.22, brightness = open_water and 0.55 or 0.35 },
        },
        notes = notes,
    }
end
return {
    free = { version = 1 },
    music = {
        version = 1, cue = "river-glass", bank = "instruments",
        tempo_milli_bpm = 100000, beats_per_bar = 4,
        ticks_per_quarter = 96, phrase_ticks = 1536,
        parts = {
            { id = "melody", voice = "reed" },
            { id = "harmony", voice = "warm-chord" },
            { id = "bass", voice = "round-bass" },
            { id = "answer", voice = "glint" },
        },
        moods = { arrange(false), arrange(true) }, default_mood = "harbour",
    },
}
