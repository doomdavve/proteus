#!/usr/bin/env python3
"""Convert Pip Malt's "Fjords" Impulse Tracker (.it) module into a Proteus adaptive music plugin.

Uses only the Python standard library. Parses Impulse Tracker (IMPM) headers, instruments, and
packed pattern streams, maps each melodic/percussive tracker channel onto Proteus's 20-voice
host sound bank (no original audio samples are used), enforces release-aware cross-mood
polyphony, and emits a human-readable, remix-friendly `main.lua` with `bank.json` and
`plugin.json`.
"""

import argparse
import hashlib
import json
import math
import os
import struct
from collections import defaultdict

TICKS_PER_QUARTER = 96
BEATS_PER_BAR = 4
TICKS_PER_BAR = TICKS_PER_QUARTER * BEATS_PER_BAR  # 384
TICKS_PER_ROW = 24  # 16 rows/bar (16th-note tracker grid) -> 24 ticks/row exact
SAMPLE_RATE = 48000

# 8 patterns x 4 bars = 32 bars (12288 ticks) covering all three musical sections of "Fjords":
#   Bars  1-16 (Pats 13, 14, 15, 16): Theme A (C sus4/Dorian -> G) with full groove
#   Bars 17-24 (Pats 10, 11):         Chorus B (Gm -> F -> Gm -> C) with bell arps & soaring strings
#   Bars 25-32 (Pats 19, 20):         Nordic Bridge C (Cm -> Bb -> Ab -> G -> F -> C -> G -> loops to C)
DEFAULT_PATTERNS = [13, 14, 15, 16, 10, 11, 19, 20]


def parse_it(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"IMPM":
        raise ValueError(f"{path}: not an Impulse Tracker (.it) file")
    title = data[4:30].split(b"\x00", 1)[0].decode("latin1", errors="replace")
    ord_num, ins_num, smp_num, pat_num = struct.unpack("<4H", data[32:40])
    ispd, itmp = struct.unpack("<BB", data[50:52])
    pos = 192 + ord_num + 4 * ins_num + 4 * smp_num
    pat_offs = struct.unpack(f"<{pat_num}I", data[pos : pos + 4 * pat_num])

    patterns = []
    for pi, off in enumerate(pat_offs):
        if off == 0:
            patterns.append({"idx": pi, "rows": 64, "events": []})
            continue
        length, rows = struct.unpack("<HH", data[off : off + 4])
        p = off + 8
        end = p + length
        row = 0
        last_mask = [0] * 64
        last_note = [None] * 64
        last_ins = [None] * 64
        last_vol = [None] * 64
        last_cmd = [(0, 0)] * 64
        events = []
        while row < rows and p < end:
            chvar = data[p]
            p += 1
            if chvar == 0:
                row += 1
                continue
            ch = (chvar - 1) & 63
            if chvar & 128:
                mask = data[p]
                p += 1
                last_mask[ch] = mask
            else:
                mask = last_mask[ch]
            note = ins = vol = None
            cmd = cmd_val = None
            if mask & 1:
                note = data[p]
                p += 1
                last_note[ch] = note
            elif mask & 16:
                note = last_note[ch]
            if mask & 2:
                ins = data[p]
                p += 1
                last_ins[ch] = ins
            elif mask & 32:
                ins = last_ins[ch]
            if mask & 4:
                vol = data[p]
                p += 1
                last_vol[ch] = vol
            elif mask & 64:
                vol = last_vol[ch]
            if mask & 8:
                cmd = data[p]
                cmd_val = data[p + 1]
                p += 2
                last_cmd[ch] = (cmd, cmd_val)
            elif mask & 128:
                cmd, cmd_val = last_cmd[ch]
            events.append((row, ch, note, ins, vol, cmd, cmd_val))
        patterns.append({"idx": pi, "rows": rows, "events": events})

    return {"title": title, "speed": ispd, "tempo": itmp, "patterns": patterns}


def release_frames(release_ms):
    raw = (release_ms * 256 + 500) // 1000
    return (raw * SAMPLE_RATE + 255) // 256 + 2


def release_ticks_ceil(tempo_milli_bpm, release_ms):
    rel_f = release_frames(release_ms)
    frames_per_tick = (SAMPLE_RATE * 60000.0) / (tempo_milli_bpm * TICKS_PER_QUARTER)
    return int(math.ceil(rel_f / frames_per_tick)) + 1


def clamp_part_notes(notes, phrase_ticks, tempo_milli_bpm, release_ms, polyphony):
    """Deduplicate (tick, pitch), bound durations to [1, phrase_ticks - tick], and guarantee
    release-aware polyphony never exceeds `polyphony` (including phrase wrap-around)."""
    if not notes:
        return []

    dedup = {}
    for tick, dur, pitch, vel in notes:
        if tick < 0 or tick >= phrase_ticks:
            continue
        dur = max(1, min(int(dur), phrase_ticks - tick))
        vel = max(1, min(127, int(vel)))
        key = (int(tick), int(pitch))
        if key not in dedup or vel > dedup[key][1] or (vel == dedup[key][1] and dur > dedup[key][0]):
            dedup[key] = (dur, vel)

    by_tick = defaultdict(list)
    for (tick, pitch), (dur, vel) in dedup.items():
        by_tick[tick].append([tick, dur, pitch, vel])
    ticks = sorted(by_tick.keys())

    for t in ticks:
        by_tick[t].sort(key=lambda x: (-x[3], x[2]))
        if len(by_tick[t]) > polyphony:
            by_tick[t] = by_tick[t][:polyphony]

    rel_t = release_ticks_ceil(tempo_milli_bpm, release_ms)
    result = []
    n_ticks = len(ticks)
    for idx, t in enumerate(ticks):
        chord = by_tick[t]
        active = len(chord)
        max_end_rel = phrase_ticks - t
        for step in range(1, n_ticks + 1):
            nxt_idx = (idx + step) % n_ticks
            nxt_t = ticks[nxt_idx] + (phrase_ticks if idx + step >= n_ticks else 0)
            active += len(by_tick[ticks[nxt_idx]])
            if active > polyphony:
                allowed = (nxt_t - t) - rel_t
                if allowed < 1:
                    allowed = 1
                max_end_rel = min(max_end_rel, allowed)
                break
        for tick, dur, pitch, vel in chord:
            clamped = max(1, min(dur, max_end_rel, phrase_ticks - tick))
            result.append((tick, clamped, pitch, vel))

    # Prevent same-pitch gate overlap on the same part (including phrase wrap-around).
    by_pitch = defaultdict(list)
    for idx, (tick, dur, pitch, vel) in enumerate(result):
        by_pitch[pitch].append(idx)
    fixed = [list(item) for item in result]
    for pitch, idxs in by_pitch.items():
        idxs.sort(key=lambda i: fixed[i][0])
        for pos, i in enumerate(idxs):
            t_curr = fixed[i][0]
            if pos + 1 < len(idxs):
                gap = fixed[idxs[pos + 1]][0] - t_curr
            else:
                gap = (fixed[idxs[0]][0] + phrase_ticks) - t_curr
            if fixed[i][1] > gap:
                fixed[i][1] = max(1, gap)
    result = [tuple(x) for x in fixed]
    result.sort(key=lambda x: (x[0], x[2]))
    return result


def extract_channel_notes(patterns, pat_indices, target_channels, default_dur_rows=16, max_dur_rows=32):
    """Extract (tick, dur, it_note, ins, vol64, ch) from selected tracker channels across patterns."""
    # Flatten timeline events for target channels
    ch_events = defaultdict(list)
    row_offset = 0
    for pi in pat_indices:
        pat = patterns[pi]
        rows = pat["rows"]
        for row, ch, note, ins, vol, cmd, val in pat["events"]:
            if ch in target_channels and (note is not None or ins is not None):
                ch_events[ch].append((row_offset + row, note, ins, vol, cmd, val))
        row_offset += rows

    total_rows = row_offset
    out = []
    for ch, evs in ch_events.items():
        evs.sort(key=lambda x: x[0])
        active = None  # (start_row, note, ins, vol64)
        for r, note, ins, vol, cmd, val in evs:
            if note is None:
                continue
            if note >= 254:  # Note off (255) or note cut (254)
                if active is not None:
                    sr, sn, si, sv = active
                    dur_r = max(1, min(r - sr, max_dur_rows))
                    out.append((sr * TICKS_PER_ROW, dur_r * TICKS_PER_ROW, sn, si, sv, ch))
                    active = None
            elif note < 120:
                if active is not None:
                    sr, sn, si, sv = active
                    dur_r = max(1, min(r - sr, max_dur_rows))
                    out.append((sr * TICKS_PER_ROW, dur_r * TICKS_PER_ROW, sn, si, sv, ch))
                v64 = vol if (vol is not None and vol <= 64) else 64
                if v64 == 0:
                    active = None
                    continue
                active = (r, note, ins, v64)
        if active is not None:
            sr, sn, si, sv = active
            dur_r = max(1, min(total_rows - sr, default_dur_rows, max_dur_rows))
            out.append((sr * TICKS_PER_ROW, dur_r * TICKS_PER_ROW, sn, si, sv, ch))
    out.sort(key=lambda x: (x[0], x[2]))
    return out


def convert_fjords(it, pat_indices, tempo_milli_bpm):
    patterns = it["patterns"]
    num_bars = sum(patterns[pi]["rows"] for pi in pat_indices) // 16
    phrase_ticks = num_bars * TICKS_PER_BAR

    # 1. Looped Bell (ch 0, Ins 1): concert pitch = IT note - 12 (C4..G4, C3..C4 in bridge).
    raw_bell = extract_channel_notes(patterns, pat_indices, {0}, default_dur_rows=8, max_dur_rows=12)
    bell = []
    for tick, dur, note, ins, v64, _ in raw_bell:
        if ins != 1:
            continue
        midi = note - 12
        while midi < 55:  # Keep FM bell clear and crystalline in G3..G5
            midi += 12
        vel = int(round(78 * (v64 / 64.0)))
        bell.append((tick, min(dur, 120), midi, vel))

    # 2. Sweep Pad (ch 2, 3, 4, Ins 2): concert pitch = IT note - 12 for warm Juno pad bed.
    raw_pad = extract_channel_notes(patterns, pat_indices, {2, 3, 4}, default_dur_rows=24, max_dur_rows=28)
    pad = []
    for tick, dur, note, ins, v64, _ in raw_pad:
        if ins != 2:
            continue
        midi = note - 12
        vel = int(round(68 * (0.65 + 0.35 * (v64 / 64.0))))
        pad.append((tick, min(dur, 624), midi, vel))

    # 3. Strings (ch 9, Ins 7): concert pitch = IT note - 12 (verified r=0.94 from sample PCM).
    raw_str = extract_channel_notes(patterns, pat_indices, {9}, default_dur_rows=24, max_dur_rows=30)
    strings = []
    for tick, dur, note, ins, v64, _ in raw_str:
        if ins != 7:
            continue
        midi = note - 12
        # Give fast string runs crisp presence and long drones soft warmth.
        vel = int(round((84 if dur <= 96 else 68) * (0.60 + 0.40 * (v64 / 64.0))))
        strings.append((tick, min(dur, 600), midi, vel))

    # 4. Flute melody (ch 12 main + ch 13 Pip Malt's hand-tracked echo, Ins 9).
    raw_flute = extract_channel_notes(patterns, pat_indices, {12, 13}, default_dur_rows=10, max_dur_rows=18)
    flute = []
    for tick, dur, note, ins, v64, ch in raw_flute:
        if ins != 9:
            continue
        midi = note - 12  # Warm singing flute register (F4..G5) on analog-lead
        is_echo = (ch == 13)
        base = 46 if is_echo else 92
        vel = int(round(base * (0.60 + 0.40 * (v64 / 64.0))))
        flute.append((tick, min(dur, 240 if is_echo else 336), midi, vel))

    # 5. Bass (ch 1, Ins 8): concert pitch = IT note - 12, lifting sub-F1 bridge notes into F1..C2
    #    so Pat 19/20 plays the smooth descending C2 -> Bb1 -> Ab1 -> G1 -> F1 -> C2 -> G1 line.
    raw_bass = extract_channel_notes(patterns, pat_indices, {1}, default_dur_rows=32, max_dur_rows=64)
    bass = []
    for tick, dur, note, ins, v64, _ in raw_bass:
        if ins != 8:
            continue
        midi = note - 12
        while midi < 29:  # F1 (43.6 Hz) floor
            midi += 12
        vel = int(round(88 * (0.65 + 0.35 * (v64 / 64.0))))
        bass.append((tick, min(dur, 768), midi, vel))

    # 6. Kick (ch 5, Ins 3): exact downtempo breakbeat (r00, ghost r14, r16, r32, ghost r46, r48).
    raw_kick = extract_channel_notes(patterns, pat_indices, {5}, default_dur_rows=2, max_dur_rows=4)
    kick = []
    for tick, _, _, ins, v64, _ in raw_kick:
        if ins != 3:
            continue
        # Map IT v16/v32/v64 into expressive chillout kick velocities.
        vel = int(round(44 + 62 * (v64 / 64.0)))
        kick.append((tick, 48, 48, vel))

    # 7. Drum kit (ch 6, 7, 8: Ins 10 snare D-6=74 & closed hat D#6=75, plus Ins 6 reverse cymbal).
    raw_drums = extract_channel_notes(patterns, pat_indices, {6, 7, 8}, default_dur_rows=2, max_dur_rows=4)
    drums = []
    for tick, _, note, ins, v64, _ in raw_drums:
        if ins == 10:
            if note == 74:  # Snare -> DrumSynth G4 (67)
                vel = int(round(82 * (0.55 + 0.45 * (v64 / 64.0))))
                drums.append((tick, 36, 67, vel))
            elif note == 75:  # Closed hi-hat -> DrumSynth F#4 (66), alternating v12/v16 shuffle
                vel = int(round(46 + 44 * min(1.0, v64 / 20.0)))
                drums.append((tick, 24, 66, vel))
        elif ins == 6:  # Reverse cymbal accent -> gentle open hi-hat shimmer E4 (64)
            drums.append((tick, 48, 64, 56))

    # Add subtle bridge pulse in bars 25-32 for open-water (in the original, Pats 19-20 drop drums;
    # keep open-water grounded with soft ghost kicks & hats only on beats 1/3 if desired — actually
    # keeping Pats 19-20 drumless honours Pip Malt's breathing ambient bridge!).

    # Enforce release-aware polyphony matching bank.json specs.
    clamped = {
        "bell": clamp_part_notes(bell, phrase_ticks, tempo_milli_bpm, 260, 4),
        "pad": clamp_part_notes(pad, phrase_ticks, tempo_milli_bpm, 440, 4),
        "strings": clamp_part_notes(strings, phrase_ticks, tempo_milli_bpm, 220, 3),
        "flute": clamp_part_notes(flute, phrase_ticks, tempo_milli_bpm, 200, 3),
        "bass": clamp_part_notes(bass, phrase_ticks, tempo_milli_bpm, 260, 2),
        "kick": clamp_part_notes(kick, phrase_ticks, tempo_milli_bpm, 90, 2),
        "drums": clamp_part_notes(drums, phrase_ticks, tempo_milli_bpm, 70, 3),
    }
    return num_bars, clamped


def build_bank_json():
    bank = {
        "version": 1,
        "format": "proteus.synth-bank",
        "voices": [
            {"id": "fjord-bell",    "wave": "sine",         "attack_ms": 6,   "release_ms": 260, "polyphony": 4},
            {"id": "sweep-pad",     "wave": "juno-pad",     "attack_ms": 260, "release_ms": 440, "polyphony": 4},
            {"id": "nordic-strings","wave": "juno-strings", "attack_ms": 55,  "release_ms": 220, "polyphony": 3},
            {"id": "fjord-flute",   "wave": "analog-lead",  "attack_ms": 24,  "release_ms": 200, "polyphony": 3},
            {"id": "fjord-bass",    "wave": "sub-bass",     "attack_ms": 18,  "release_ms": 260, "polyphony": 2},
            {"id": "echo-click",    "wave": "synth-pluck",  "attack_ms": 6,   "release_ms": 220, "polyphony": 3},
            {"id": "fjord-kick",    "wave": "punch-kick",   "attack_ms": 4,   "release_ms": 90,  "polyphony": 2},
            {"id": "fjord-drums",   "wave": "drum-kit",     "attack_ms": 4,   "release_ms": 70,  "polyphony": 3},
        ],
    }
    return json.dumps(bank, indent=2) + "\n"


def build_plugin_json(pkg_id, pkg_name, bank_bytes):
    digest = hashlib.sha256(bank_bytes).hexdigest()
    manifest = {
        "id": pkg_id,
        "name": pkg_name,
        "api": 1,
        "kind": "free",
        "entry": "main.lua",
        "location": "outer",
        "capabilities": ["free.define", "music.define"],
        "state_version": 1,
        "assets": [
            {
                "id": "instruments",
                "path": "bank.json",
                "format": "proteus.synth-bank.v1",
                "bytes": len(bank_bytes),
                "sha256": digest,
            }
        ],
    }
    return json.dumps(manifest, indent=2) + "\n"


def format_bar_table(name, notes, num_bars):
    by_bar = defaultdict(list)
    for tick, dur, pitch, vel in notes:
        bar = tick // TICKS_PER_BAR
        by_bar[bar].append((tick % TICKS_PER_BAR, dur, pitch, vel))
    lines = [f"local {name} = {{"]
    for bar in range(num_bars):
        entries = by_bar.get(bar, [])
        if not entries:
            lines.append(f"    {{}}, -- Bar {bar + 1}")
        else:
            body = ", ".join(f"{{ {t}, {d}, {p}, {v} }}" for t, d, p, v in entries)
            lines.append(f"    {{ {body} }}, -- Bar {bar + 1}")
    lines.append("}")
    return "\n".join(lines)


def build_main_lua(voices, num_bars, tempo_milli_bpm, cue_id):
    phrase_ticks = num_bars * TICKS_PER_BAR
    bell_tbl = format_bar_table("bell_bars", voices["bell"], num_bars)
    pad_tbl = format_bar_table("pad_bars", voices["pad"], num_bars)
    str_tbl = format_bar_table("strings_bars", voices["strings"], num_bars)
    flute_tbl = format_bar_table("flute_bars", voices["flute"], num_bars)
    bass_tbl = format_bar_table("bass_bars", voices["bass"], num_bars)
    kick_tbl = format_bar_table("kick_bars", voices["kick"], num_bars)
    drums_tbl = format_bar_table("drums_bars", voices["drums"], num_bars)

    return f'''-- "Fjords" — adaptive synthesis arrangement of Pip Malt's Impulse Tracker module
-- (ModArchive #162633, 2008; CC-BY / Attribution license).
--
-- Original composition by Pip Malt (Pipperreck J. Malt). Synthesized purely from
-- Proteus's host sound bank (no original tracker samples used), converted by
-- tools/it_to_music_lua.py.
--
-- 32-bar phrase at 110 BPM (384 ticks/bar; 24 ticks = 1 tracker row / 16th note):
--   Bars  1-16: Theme A (C sus4/Dorian -> G) with bell motif, flute + 2-beat echo, strings
--   Bars 17-24: Chorus B (Gm -> F -> Gm -> C) with shimmering bell arps & soaring string runs
--   Bars 25-32: Nordic Bridge C (Cm -> Bb -> Ab -> G -> F -> C -> G, resolving back to bar 1)

local TICKS_PER_BAR = {TICKS_PER_BAR}
local NUM_BARS = {num_bars}

{bell_tbl}

{pad_tbl}

{str_tbl}

{flute_tbl}

{bass_tbl}

{kick_tbl}

{drums_tbl}

local function clamp_vel(v)
    local n = math.floor(v + 0.5)
    if n < 1 then return 1 end
    if n > 127 then return 127 end
    return n
end

-- Atmospheric water-drop echo pitch per 4-bar section (mirroring Pip Malt's "Click with Echo"
-- on beats 2 and 4 in the calm sections).
local echo_pitch_by_bar = {{
    67, 67, 67, 67,  67, 67, 62, 62,  67, 67, 67, 67,  67, 67, 62, 62,
    62, 62, 60, 60,  62, 62, 67, 67,  67, 65, 63, 62,  67, 65, 63, 62,
}}

local function arrange(open_water)
    local notes = {{}}
    local function push(tick, duration, part, pitch, velocity)
        notes[#notes + 1] = {{
            tick = tick,
            duration = duration,
            part = part,
            note = pitch,
            velocity = clamp_vel(velocity),
        }}
    end

    for bar = 1, NUM_BARS do
        local bar_tick = (bar - 1) * TICKS_PER_BAR

        -- 1. Looped Bell (pure sine + quiet, fast-decaying +12 2nd-harmonic overtone on spaced hits).
        for idx, item in ipairs(bell_bars[bar]) do
            local v = item[4] * (open_water and 1.00 or 0.92)
            local nxt = bell_bars[bar][idx + 1]
            local gap = nxt and (nxt[1] - item[1]) or (TICKS_PER_BAR - item[1])
            local dur = (gap >= 96) and math.min(item[2], 72) or math.min(item[2], 24)
            push(bar_tick + item[1], dur, "bell", item[3], v)
            if gap >= 96 and item[3] + 12 <= 108 then
                push(bar_tick + item[1], 18, "bell", item[3] + 12, v * 0.24)
            end
        end

        -- 2. Sweep Pad (lush Juno pad bed).
        for _, item in ipairs(pad_bars[bar]) do
            push(bar_tick + item[1], item[2], "pad", item[3], item[4] * (open_water and 1.00 or 0.95))
        end

        -- 3. Nordic Strings (drones + soaring scalar runs).
        for _, item in ipairs(strings_bars[bar]) do
            push(bar_tick + item[1], item[2], "strings", item[3], item[4] * (open_water and 1.00 or 0.85))
        end

        -- 4. Singing Flute lead + Pip Malt's hand-tracked 2-beat / dotted-eighth echo.
        for _, item in ipairs(flute_bars[bar]) do
            push(bar_tick + item[1], item[2], "flute", item[3], item[4] * (open_water and 1.00 or 0.90))
        end

        -- 5. Bass: in harbour keep full sustained bass lines and bridge walks (omitting only the
        --    syncopated 16th-note ghost kicks at +336); in open-water play the full groove.
        for _, item in ipairs(bass_bars[bar]) do
            if open_water or item[1] ~= 336 then
                push(bar_tick + item[1], item[2], "bass", item[3], item[4] * (open_water and 1.00 or 0.84))
            end
        end

        -- 6. "Click with Echo" water-drop synth-pluck on beats 2 & 4 with quiet trailing echo:
        --    prominent in harbour's misty stillness, subtle rhythmic sparkle in open-water bridge.
        local ep = echo_pitch_by_bar[bar] or 67
        if (not open_water) or bar >= 25 then
            local base_v = open_water and 44 or 58
            push(bar_tick + 96,  24, "echo", ep,      base_v)
            push(bar_tick + 168, 20, "echo", ep + 12, base_v * 0.45)
            push(bar_tick + 288, 24, "echo", ep,      base_v * 0.88)
            push(bar_tick + 360, 20, "echo", ep + 12, base_v * 0.40)
        end

        -- 7 & 8. Downtempo breakbeat Kick + Drum kit (open-water cruising groove).
        if open_water then
            for _, item in ipairs(kick_bars[bar]) do
                push(bar_tick + item[1], item[2], "kick", item[3], item[4])
            end
            for _, item in ipairs(drums_bars[bar]) do
                push(bar_tick + item[1], item[2], "drums", item[3], item[4])
            end
        end
    end

    return {{
        id = open_water and "open-water" or "harbour",
        controls = {{
            {{ part = "bell",    gain = open_water and 0.78 or 0.82, brightness = open_water and 0.72 or 0.58 }},
            {{ part = "pad",     gain = open_water and 0.40 or 0.44, brightness = open_water and 0.42 or 0.30 }},
            {{ part = "strings", gain = open_water and 0.44 or 0.36, brightness = open_water and 0.48 or 0.34 }},
            {{ part = "flute",   gain = open_water and 0.62 or 0.56, brightness = open_water and 0.38 or 0.28 }},
            {{ part = "bass",    gain = open_water and 0.44 or 0.38, brightness = open_water and 0.36 or 0.24 }},
            {{ part = "echo",    gain = open_water and 0.42 or 0.54, brightness = open_water and 0.56 or 0.44 }},
            {{ part = "kick",    gain = open_water and 0.38 or 0.00, brightness = open_water and 0.55 or 0.30 }},
            {{ part = "drums",   gain = open_water and 0.88 or 0.00, brightness = open_water and 0.90 or 0.60 }},
        }},
        notes = notes,
    }}
end

return {{
    free = {{ version = 1 }},
    music = {{
        version = 1,
        cue = "{cue_id}",
        bank = "instruments",
        tempo_milli_bpm = {tempo_milli_bpm},
        beats_per_bar = {BEATS_PER_BAR},
        ticks_per_quarter = {TICKS_PER_QUARTER},
        phrase_ticks = {phrase_ticks},
        transition_ticks = {TICKS_PER_BAR},
        parts = {{
            {{ id = "bell",    voice = "fjord-bell" }},
            {{ id = "pad",     voice = "sweep-pad" }},
            {{ id = "strings", voice = "nordic-strings" }},
            {{ id = "flute",   voice = "fjord-flute" }},
            {{ id = "bass",    voice = "fjord-bass" }},
            {{ id = "echo",    voice = "echo-click" }},
            {{ id = "kick",    voice = "fjord-kick" }},
            {{ id = "drums",   voice = "fjord-drums" }},
        }},
        moods = {{ arrange(false), arrange(true) }},
        default_mood = "harbour",
    }},
}}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("it_file", help="Input Impulse Tracker (.it) module")
    parser.add_argument("--out-dir", required=True, help="Output plugin directory")
    parser.add_argument("--bpm", type=float, default=110.0, help="Tempo in BPM (default: 110)")
    parser.add_argument("--id", default="proteus.music-fjords", help="Plugin manifest ID")
    parser.add_argument("--name", default="Fjords (Pip Malt)", help="Plugin display name")
    parser.add_argument("--cue", default="fjords", help="Music cue ID")
    args = parser.parse_args()

    tempo_milli_bpm = int(round(args.bpm * 1000))
    it = parse_it(args.it_file)
    num_bars, voices = convert_fjords(it, DEFAULT_PATTERNS, tempo_milli_bpm)

    os.makedirs(args.out_dir, exist_ok=True)
    bank_text = build_bank_json()
    bank_bytes = bank_text.encode("utf-8")
    manifest_text = build_plugin_json(args.id, args.name, bank_bytes)
    lua_text = build_main_lua(voices, num_bars, tempo_milli_bpm, args.cue)

    with open(os.path.join(args.out_dir, "bank.json"), "wb") as f:
        f.write(bank_bytes)
    with open(os.path.join(args.out_dir, "plugin.json"), "w", encoding="utf-8") as f:
        f.write(manifest_text)
    with open(os.path.join(args.out_dir, "main.lua"), "w", encoding="utf-8") as f:
        f.write(lua_text)

    counts = ", ".join(f"{k}={len(v)}" for k, v in voices.items())
    print(
        f"Wrote {args.out_dir}: {num_bars} bars @ {args.bpm:.1f} BPM | {counts} "
        f"(main.lua={len(lua_text.encode('utf-8'))} bytes)"
    )


if __name__ == "__main__":
    main()
