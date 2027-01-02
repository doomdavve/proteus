-- The second party: from the evening that somebody rings the pot until everybody has gone home.
-- It goes on where modules/known.lua stops, once a story DONE is "ready", and has the same kind of
-- functions. The words are in modules/feast.lua, and what there is to see in modules/guests.lua.
--
-- It is in one of these PHASES, and can be left and come back to in all of them:
--   ready   nobody likes to go first. The cook can ring.
--   rung    (a story DONE) It has been heard. The harbour master has a boat, and guests to receive.
--   out     PLAN B leads the way, with his wife aboard. The villages are fetched in any order.
--   off     the player has stepped into another boat in the middle of it, and PLAN B waits at that
--           quay. Everybody has gone home, and comes along again as soon as she is taken out: no
--           village is asked twice.
--   table   the evening in Gjestehavn, one panel of feast.evening after another
--   over    (a story DONE, "party") Every quay has its people again.
-- s.party = { GOT = the villages that were fetched, STEP = the panel of the evening, STAYED = how
-- often they stayed a little; TAKING: the harbour master is starting the engine }. s.waiting is the
-- favour that was put down on his jetty for so long. s.dawn: it is still the morning after.
--
-- Then it is over, for ever, and once in a while the harbour master has next year's invitations. They
-- go to the seven villages, and he says thank you: there is no other party. s.after = { SINCE = the
-- count of favours when that last happened, ROUNDS = how often, GOT = who has had theirs, or nil when
-- nobody is asked; AWAY: the player has called somewhere else; ASKED: they have said that they could
-- do it themselves now; and by its name each favour that only one village asks for, once it has }.
local words, known, renamed = require("feast"), require("known"), require("renamed")
local HOST, COOK, ROD = "GJESTEHAVN", "GRYTHOLMEN", "SILDVIK"
local WIFE = "who.wife"
local SEVEN = { "SALTVIKA", "HAVNHOLMEN", "KIRKEVIK", "NORDVÅG", COOK, "SKJÆRVIK", "FISKEVÆR" }
local BYE = { id = "bye", label = "row.bye" }
local WHERE = { id = "where", label = "row.where" }
local OTHER = { id = "swap" } -- A boat of theirs that lies here, if there is one.

local steps = {}
for i, panel in ipairs(words.evening) do steps[panel[1]] = i end

local party = { here = known.here }

function party.phase(s)
  if not s.done.ready then return end
  if s.done.party then return "over" end
  if not s.done.rung then return "ready" end
  if not s.party or s.party.taking then return "rung" end
  return s.party.step and "table" or s.boat == "plan_b" and "out" or "off"
end

-- Once it is over: also in a save from when there was nothing after it. What a place had still to
-- say of the last favour is from before the party.
function party.settle(s)
  if s.done.party and not s.after then s.after, s.recall = { since = s.count, rounds = 0 }, {} end
end

-- Whether he has the invitations in his hand.
local function due(s)
  local a = s.after
  return a and a.away and not a.got and s.count - a.since >= (a.rounds == 0 and 2 or 6)
end

-- The villages that have not had theirs.
local function unasked(s)
  local names = {}
  for _, name in ipairs(SEVEN) do
    if not s.after.got[name] then names[#names + 1] = name end
  end
  return names
end

local function has(names, at)
  for _, name in ipairs(names) do
    if name == at then return true end
  end
end

-- LIST has something else to say each time that they go round.
local function in_turn(s, list) return list[s.after.rounds % #list + 1] end

function party.count(s)
  local n = 0
  for _, name in ipairs(SEVEN) do n = n + (s.party and s.party.got and s.party.got[name] and 1 or 0) end
  return n
end

-- Whether the people of AT have come along: they are at sea, or at the table.
function party.fetched(s, at)
  local phase = party.phase(s)
  return phase == "table" or phase == "out" and s.party.got[at] or false
end

-- Whether the evening has come as far as the panel ID.
function party.since(s, id)
  return party.phase(s) == "table" and steps[s.party.step] >= steps[id]
end

local function text(s, words_or) return type(words_or) == "function" and words_or(s) or words_or end

-- The panel of the evening that they are at, as { text, rows, who }.
local function panel(s)
  local _, who, says, row = table.unpack(words.evening[steps[s.party.step]])
  local rows = { { id = "tale_next", label = row }, BYE }
  if s.party.step == "rest" then
    rows = { { id = "tale_stay", label = words.stay }, { id = "tale_next", label = words.leave }, BYE }
    local n = s.party.stayed or 0
    if n > 0 then who, says = table.unpack(words.staying[(n - 1) % #words.staying + 1]) end
  end
  return { text(s, says), rows, who }
end

-- What is said at AT for as long as it is not an ordinary day there, as { text, rows, who }; or nil.
function party.scene(s, at)
  local phase = party.phase(s)
  if phase == "table" then
    if at == HOST then return panel(s) end
    if at == ROD and not party.since(s, "dance") then return { words.only_looking, { BYE } } end
    local note = words.notes_on_doors
    return { note[at] or note[2], { { id = "bye", label = words.leave_note } }, note[1] }
  elseif phase == "out" then
    local fetch, rows = words.fetch[at], { WHERE, OTHER, BYE }
    if fetch and s.party.got[at] then
      if at == "SKJÆRVIK" then return { words.not_yet, rows } end
      return { words.seen[(s.calls and s.calls[at] or 0) % #words.seen + 1], rows, WIFE }
    end
    if fetch then table.insert(rows, 1, { id = "tale_well", label = fetch[2] }) end
    return { fetch and fetch[1] or at == HOST and words.tables or at == ROD and words.only_looking or words.race, rows }
  end
end

-- On calling at AT.
function party.called(s, at, said)
  if party.phase(s) == "out" and at == HOST and party.count(s) == #SEVEN then
    s.party.step = words.evening[1][1]
  end
  local a = party.phase(s) == "over" and s.after
  if not a then return known.called(s, at, said) end
  known.called(s, at, true) -- What it greets with is from before.
  a.away = a.away or at ~= HOST
  if said or at ~= ROD or not a.got or a.seen then return said end
  a.seen = true
  return in_turn(s, words.post.postman)
end

-- They have sailed. Who has not cast off yet has not taken the boat for it.
function party.left(s)
  known.left(s)
  if s.party and s.party.taking then s.party = nil end
  s.dawn = nil
end

-- Whether PLAN B is where they set out, for the harbour master to cast off.
local function she_is_here(s)
  return s.boat == "plan_b" or s.lies.plan_b == HOST
end

function party.row(s, at)
  local phase = party.phase(s)
  if phase == "ready" and at == COOK then return "tale_ring", words.ring end
  if phase == "rung" and at == HOST then return "tale_go", words.go end
  if phase ~= "over" or not s.after then return end
  if at == HOST and due(s) then return "tale_mind", words.post.mind end
  if not s.after.got then return end
  if at == HOST and #unasked(s) == 0 then return "tale_thanks", words.post.back end
  if has(unasked(s), at) then return "tale_post", words.post.row end
end

-- Next year's invitations: the scene that follows on the row ID at AT.
local function post(s, at, id)
  local a, says = s.after, words.post
  if at == HOST and due(s) then
    if id == "tale_mind" then
      return { in_turn(s, says.ask), { { id = "tale_take", label = says.take }, { id = "bye", label = "row.no" } } }
    elseif id == "tale_take" then
      a.got, a.seen = {}, nil
      return { in_turn(s, says.given), { WHERE, { id = "bye", label = "row.on_my_way" } } }
    end
  elseif a.got and id == "tale_post" and has(unasked(s), at) then
    a.got[at] = true
    return { in_turn(s, says[at]) }, true
  elseif a.got and id == "tale_thanks" and at == HOST and #unasked(s) == 0 then
    local scene = { in_turn(s, says.thanks) }
    a.got, a.since, a.rounds = nil, s.count, a.rounds + 1
    return scene, true
  end
end

-- One of the LINES of a scene, whose rows are called NAME and a number.
local function line(s, lines, name, i)
  local says, row, who, pip = table.unpack(lines[i])
  local next = lines[i + 1] and { id = "tale_" .. name .. i + 1, label = row }
    or { id = "bye", label = row or "row.bye" }
  local rows = { next }
  if next.id ~= "bye" then rows[2] = BYE end
  return { text(s, says), rows, who, pip }
end

local function which(id, name)
  if id == "tale_" .. name then return 1 end
  for i = 2, 9 do
    if id == "tale_" .. name .. i then return i end
  end
end

-- The scene that follows on the row ID at AT, and whether they are the happier for it. TAKE is set
-- when PLAN B is needed from now on.
function party.choose(s, at, id)
  local phase = party.phase(s)
  local ring, go = which(id, "ring"), which(id, "go")
  if phase == "ready" and at == COOK and ring then
    local scene = line(s, words.ringing, "ring", ring)
    if ring == 4 then s.done.rung = true end
    return scene, ring == 4
  elseif phase == "rung" and at == COOK and ring == 5 then -- They hear it to the end.
    return line(s, words.ringing, "ring", 5)
  elseif phase == "rung" and at == HOST and go and not she_is_here(s) then -- Without her it cannot begin.
    return { { words.elsewhere, renamed.shown(s.lies.plan_b) },
      { WHERE, { id = "swap" }, { id = "bye", label = "row.on_my_way" } } }
  elseif phase == "rung" and at == HOST and go then
    local scene = line(s, words.going, "go", go)
    if go == 3 then
      s.party = { taking = true }
      scene.take = true
    elseif go == #words.going then
      s.party = { got = {} }
      scene[2] = { WHERE, { id = "bye", label = words.going[go][2] } }
    end
    return scene, go == #words.going
  elseif phase == "out" and words.fetch[at] then
    local fetch = words.fetch[at]
    if id == "tale_well" and not s.party.got[at] then
      return { words.well, { { id = "tale_come", label = words.pause }, BYE }, WIFE }
    elseif id == "tale_come" and not s.party.got[at] then
      s.party.got[at] = true
      local pip = fetch[5]
      if at == COOK or at == "KIRKEVIK" and s.done.piano then
        local both = s.party.got[COOK] and s.party.got.KIRKEVIK and s.done.piano
        pip = words.tide[both and 2 or 1]
      end
      local rows = { WHERE, { id = "bye", label = fetch[4] } }
      if words.islands[party.count(s)] then rows = { { id = "tale_islands", label = fetch[4] }, BYE } end
      return { text(s, fetch[3]), rows, nil, pip }, true
    elseif id == "tale_islands" and words.islands[party.count(s)] then
      return { words.islands[party.count(s)], { WHERE, { id = "bye", label = words.sail_on } }, WIFE }
    end
  elseif phase == "over" and s.after then
    return post(s, at, id)
  elseif phase == "table" and at == HOST then
    if id == "tale_stay" and s.party.step == "rest" then
      s.party.stayed = (s.party.stayed or 0) + 1
      return panel(s)
    elseif id == "tale_next" then
      local i = steps[s.party.step]
      repeat
        i = i + 1
      until not words.evening[i] or not words.evening[i][5] or words.evening[i][5](s)
      if words.evening[i] and i < #words.evening - 1 then
        s.party.step = words.evening[i][1]
        return panel(s)
      end
      -- The last one: that was the party.
      local last = words.evening[i]
      s.done.party, s.party, s.dawn = true, nil, true
      party.settle(s)
      return { last[3], { { id = "bye", label = last[4] } }, last[2] }, true
    end
  end
end

function party.asked() end

function party.notes(s)
  local phase, notes = party.phase(s), words.notes
  if phase == "rung" then return { { notes.go } } end
  if phase == "off" then return { { notes.off } } end
  if phase == "table" then return { { notes.table } } end
  if phase == "over" and s.after and s.after.got then
    local left = #unasked(s)
    return { left > 0 and { notes.post, left } or { notes.back } }
  end
  if phase ~= "out" then return {} end
  local left = #SEVEN - party.count(s)
  return { left > 0 and { notes.out, left } or { notes.all } }
end

function party.goals(s)
  local phase, hints = party.phase(s), words.hints
  if phase == "ready" then
    return { { names = {}, hint = hints.nobody }, { names = { COOK }, hint = hints.ready } }
  elseif phase == "rung" then
    if not she_is_here(s) then return { { names = { s.lies.plan_b }, hint = hints.fetch } } end
    return { { names = { HOST }, hint = hints.go } }
  elseif phase == "off" then
    return { { names = { s.lies.plan_b }, hint = hints.off } }
  elseif phase == "table" then
    return { { names = { HOST }, hint = hints.table } }
  elseif phase == "over" and s.after and s.after.got then
    local names = unasked(s)
    return { #names > 0 and { names = names } or { names = { HOST }, hint = hints.back } }
  elseif phase == "out" then
    local names = {}
    for _, name in ipairs(SEVEN) do
      if not s.party.got[name] then names[#names + 1] = name end
    end
    if #names == 0 then return { { names = { HOST }, hint = hints.all } } end
    return { { names = names } }
  end
  return {}
end

function party.pip(s, name)
  local phase, pip = party.phase(s), words.pip
  if phase == "ready" then return pip.ring[name] end
  if phase == "rung" then return pip.go[name] end
  if phase == "table" then return name == HOST and pip.table or name ~= ROD and pip.empty or nil end
  if phase == "over" and s.after then
    if name == HOST and due(s) then return pip.mind end
    if not s.after.got then return end
    if name == HOST and #unasked(s) == 0 then return pip.back end
    return has(unasked(s), name) and pip.post or nil
  end
  if phase ~= "out" then return end
  if name == HOST and party.count(s) == #SEVEN then return pip.all end
  if s.party.got[name] then return name == "SKJÆRVIK" and pip.behind or pip.fetched end
  return pip.out[name]
end

-- The hour of the day that it has to be, and in how many seconds: nil for the clock's own.
function party.hour(s)
  local phase = party.phase(s)
  if s.dawn then return 6.6, 5 end
  if phase == "rung" then return words.hours.rung, 8 end
  if phase == "out" then return words.hours.out + words.hours.village * party.count(s), 20 end
  if phase ~= "table" then return end
  if party.since(s, "morning") then return 6.6, 6 end
  if party.since(s, "late") then return words.hours.late, 6 end
  if party.since(s, "dance") then return words.hours.dance, 20 end
  return words.hours.table, 10
end

return party
