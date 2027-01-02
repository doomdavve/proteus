-- Who you meet when you call at a place in a generated world, what they say and what they ask for.
-- The game reports world.opened, place.called, place.left, quay.select, boat.near, boat.refused, wake.rocked,
-- wake.spared, and with something aboard boat.leapt and boat.capsized. modules/people.lua, modules/favours.lua and
-- modules/talk.lua say who says what, and modules/cast.lua what there is to see. modules/fleet.lua
-- knows where the player's boats lie. modules/tale.lua is
-- the long story, which goes on beside the favours, and modules/party.lua how it ends.
--
-- The words themselves are in texts/en.txt, and their translations beside it. The code has only the
-- NAME of each line, or { NAME, ... } with what goes into its {1}, {2} and so on: another name, such
-- a list, or a word as it is. The state keeps names too, so a kept world can change language. Nothing
-- that happens may go by what a line says in the player's language: see hear.
local people, favours = require("people"), require("favours")
local feast = require("feast")
local boats, talk, scene = require("boats"), require("talk"), require("cast")
local renamed, tale, party = require("renamed"), require("tale"), require("party")
local fleet = require("fleet")
local shown = renamed.shown
local SECOND = 120 -- Ticks.
local FRIEND, MOST = 3, 5 -- Regard.
local EARLY = fleet.EARLY
local BIG, FISHING, OWN, LAST = fleet.BIG, fleet.FAST, fleet.OWN, fleet.LAST

-- LINE as it reads by READ, which is context.text or context.original. A name that there is no line
-- for is said as it is: a place, or a sentence that an older version kept.
local function read(by, line)
  if type(line) ~= "table" then return by(line) or line end
  local given = {}
  for i = 2, #line do given[i - 1] = read(by, line[i]) end
  return by(line[1], table.unpack(given))
end

-- LINE in the player's language, or the original where that takes more than MOST bytes. What stands
-- in the blanks can make it so; without any, the build has seen to it.
local function shown_as(c, line, most)
  local text = read(c.text, line)
  return #text <= most and text or read(c.original, line)
end

local function find(places, name)
  for i, p in ipairs(places) do
    if p.name == name then return p, i end
  end
end

local function lived_in(places, name)
  local p = find(places, name)
  return p and p.people > 0
end

-- What people.lua has of the KIND "villages", "looks", "pip" or "ask" for NAME, as things are in the
-- state S.
local function of(s, kind, name)
  local found = people[kind] and people[kind][name]
  for _, more in ipairs(people.later) do
    if (s.done[more.story] or s.job and s.job.id == more.story) and not s.done[more.without]
      and more[kind] and more[kind][name] then found = more[kind][name] end
  end
  return found
end

local function person(s, places, name)
  local _, i = find(places, name)
  local stranger = (i or 1) % #people.strangers + 1
  return of(s, "villages", name) or of(s, "strangers", stranger)
end

local function away(from, to)
  return math.sqrt((to.east - from.east) ^ 2 + (to.north - from.north) ^ 2)
end

-- 1 is north, 2 north-east, and so on round: the number of a line "wind".
local function wind(from, to)
  local turn = math.atan(to.east - from.east, to.north - from.north) / (2 * math.pi)
  return math.floor(turn * 8 + .5) % 8 + 1
end

-- The place with people that is next to TO, other than FROM.
local function neighbour(places, from, to)
  local best
  for _, p in ipairs(places) do
    if p.people > 0 and p.name ~= to.name and p.name ~= from.name and away(to, p) < 2500
      and (not best or away(to, p) < away(to, best)) then
      best = p
    end
  end
  return best
end

local function go(from, to)
  local far = away(from, to)
  return { far < 900 and "way.near" or far < 2200 and "way.medium" or "way.far", "wind." .. wind(from, to) }
end

-- "Nordvåg? Go north-east. Not far. Look for red houses with grass on top.": all that a stranger is
-- told of the way. A FRIEND also hears what lies next to it.
local function way(c, s, from, to, friend)
  local look, near = of(s, "looks", to.name), friend and neighbour(c.places, from, to)
  local line = { look and "way.look" or "way.plain", shown(to.name), go(from, to), look }
  local more = near and { "way.close", line, shown(near.name) }
  return more and #read(c.text, more) <= 160 and #read(c.original, more) <= 160 and more or line
end

-- The nearest place with people that is not on the player's chart yet, or nothing.
local function unseen(places, from)
  local best
  for _, p in ipairs(places) do
    if not p.seen and p.people > 0 and p.name ~= from.name
      and (not best or away(from, p) < away(from, best)) then
      best = p
    end
  end
  return best
end

-- What is said of the favour F since other stories have been told: its own words, or those of SINCE.
local function now(s, f)
  local out = {}
  for k, v in pairs(f) do out[k] = v end
  local since = f.since or {}
  for _, more in ipairs(since.story and { since } or since) do
    for k, v in pairs(s.done[more.story] and more or {}) do out[k] = v end
  end
  -- What was to be given away with it is gone, or has been taken before.
  if f.moved and (s.halvfem or not s.lies or s.lies[FISHING] ~= f.to) then out.done = f.moved end
  return out
end

-- What a job asks for: a story, or a small (or BULKY) favour made up to look like one.
local function favour(s, job)
  for _, f in ipairs(favours.stories) do
    if f.id == job.id then return now(s, f) end
  end
  local kind = job.bulky and favours.bulky or favours.small
  local small = now(s, kind[job.small or 1] or kind[1])
  return { id = job.id, from = job.from, to = job.to, small = true, once = small.from and small[1],
           aboard = { "note.aboard", small[1], job.to }, aboard_short = small[1],
           ask = { small[2], shown(job.to) }, row = "row.deliver", done = small[3] }
end

-- The next story of those who live AT, as { id, from, to }: a BIG one needs PLAN B.
local function story(c, s, at, big)
  local others = 0
  for _, p in ipairs(c.places) do
    if p.name ~= at and p.people > 0 then others = others + 1 end
  end
  for _, f in ipairs(favours.stories) do
    if f.from == at and not s.done[f.id] and not s.done[f.never_after] and (f.big or false) == big
      and (not f.requires or s.done[f.requires])
      and (not f.to or lived_in(c.places, f.to)) and others >= (f.rounds or 1) then
      return { id = f.id, from = at, to = f.to }
    end
  end
end

-- What the people of a place want next, as { id, from, to, small }.
local function wish(c, s, at)
  local others = {}
  for _, p in ipairs(c.places) do
    if p.name ~= at and p.people > 0 then others[#others + 1] = p.name end
  end
  local told = s.boat == BIG and story(c, s, at, true) or story(c, s, at, false)
  if told then return told end
  if #others == 0 then return end
  local bulky = s.boat == BIG and true or nil
  local to, open = others[c.random() % #others + 1], {}
  for i, f in ipairs(bulky and favours.bulky or favours.small) do
    if (not f.after or s.done[f.after]) and (not f.from or f.from == at) and (not f.to or lived_in(c.places, f.to))
      and not (f.never and (f.never == at or f.never == to)) then open[#open + 1] = { i, f.to or to } end
  end
  local small = open[c.random() % #open + 1]
  for _, one in ipairs(open) do -- What only they can ask for comes first, once.
    local f = (bulky and favours.bulky or favours.small)[one[1]]
    if f.from and not s.after[f[1]] then small = one end
  end
  return { id = "small", from = at, to = small[2], bulky = bulky, small = small[1] }
end

local function please(s, name, much)
  s.regard[name] = math.min(MOST, (s.regard[name] or 0) + much)
end

-- T is one callback: its context C, the state S, commands OUT, and the MENU, sent last.
-- SHORT is what the row says when LABEL finds no room there.
local function hud(t, id, label, value, short)
  local old = t.rows[id]
  if short and #read(t.c.text, label) > 23 then label = short end
  label = shown_as(t.c, label, 23)
  if old then
    old.label, old.value = label, value or 0
    return
  end
  for i = #t.out, 1, -1 do
    if t.out[i].kind == "hud.remove" and t.out[i].id == id then table.remove(t.out, i) end
  end
  local row = { kind = "hud.set", generation = t.c.generation, id = id, label = label,
                value = value or 0 }
  t.rows[id] = row
  t.out[#t.out + 1] = row
end

local function forget(t, id)
  t.rows[id] = nil
  for i = #t.out, 1, -1 do -- The last word on a row wins.
    if t.out[i].kind == "hud.set" and t.out[i].id == id then table.remove(t.out, i) end
  end
  for _, o in ipairs(t.out) do
    if o.kind == "hud.remove" and o.id == id then return end
  end
  t.out[#t.out + 1] = { kind = "hud.remove", generation = t.c.generation, id = id }
end

-- The notebook's two lines of where they are looking for the place s.seek. BEARING is from where they
-- asked, as { WIND, PLACE }; a world that was kept before there was one has only the row.
local function write_way(t)
  local s = t.s
  if s.look then hud(t, "seek", { "note.seek", s.seek:sub(1, 14) }) end
  local from = s.bearing
  if from then
    hud(t, "way", { "note.way", "wind.caps." .. from[1], from[2] }, 0,
      { "note.way", "wind.short." .. from[1], from[2]:sub(1, 16) })
  end
end

-- Tell the way to TO, and write it in the notebook as it was said: "NORTH-EAST OF SALTVIKA".
-- Asking again somewhere else gives another bearing on the same place.
local function direct(t, to, look)
  local s = t.s
  local here = find(t.c.places, s.at)
  s.seek, s.look, s.bearing = to.name, look or nil, { wind(here, to), here.name }
  if not look then forget(t, "seek") end
  write_way(t)
  return way(t.c, s, here, to, (s.regard[s.at] or 0) >= FRIEND)
end

local function lost_interest(t)
  t.s.seek, t.s.look, t.s.bearing = nil, nil, nil
  forget(t, "seek")
  forget(t, "way")
end

-- Whether PLAN B waits for somebody to come and ask for her.
local function earned(t) return fleet.waiting(t.s) == BIG end

-- The boat that they can ask about here, or nil. He has no time for it while there are guests to fetch.
local function boat_here(t)
  local s, id = t.s, fleet.waiting(t.s)
  if id == LAST and t.tale and s.done.rung and not s.done.party then return end
  return id and s.lies[id] == s.at and id or nil
end

local function saltvika_dinghy(t)
  local s = t.s
  return s.at == "SALTVIKA" and lived_in(t.c.places, "BÅTVIK")
    and not s.done.clock and not s.done.lunch and not s.boat and not s.fleet
    and s.count < EARLY
end

local function is_night(c)
  return c.hour ~= nil and (c.hour >= 21 or c.hour < 5)
end

local function is_evening(c)
  return c.hour ~= nil and (c.hour >= 17 or c.hour < 6)
end

local function can_sleep(t)
  return t.c.hour ~= nil and not (t.tale and party.hour(t.s))
end

-- What the night fisher has sailed over is told in the morning by whoever lives there: once for each
-- boat, and then in other words. He does not come in, as people have not visited each other for years;
-- after the party he does.
local NAMES = { [OWN] = "main.brought.name", [FISHING] = "HALV FEM", [BIG] = "PLAN B", [LAST] = "PLAN A" }
local function brought(s, id)
  local n = s.ferried[id]
  if n == 1 then return "main.brought." .. id end
  if s.done.party and n % 2 == 0 then return { "main.brought.party", NAMES[id] } end
  return { "main.brought.again." .. n // (s.done.party and 2 or 1) % 2 + 1, NAMES[id] }
end

local function has_hot_soup(s)
  return s.job ~= nil and favour(s, s.job).warm ~= nil and not s.job.spoiled
end

-- Why Pip leaves this trip to the player: the line, or nil. He steers slowly and not that softly, and
-- what has gone cold or to pieces already can come with him.
local BY_HAND = { soup = "wheel.soup", cake = "wheel.cake", exhibition = "wheel.cod" }
local function by_hand(t)
  local job = t.s.job
  if t.tale and party.phase(t.s) == "out" then return "wheel.party" end
  return job and not job.spoiled and BY_HAND[job.id] or nil
end

-- The word goes round that somebody has a boat to give away: the text, or nil when there is none.
-- Once for each of them. From then on it is on the chart. In the long story nobody needs to be sent to
-- Gjestehavn for PLAN A: the cod goes there, and so does what follows.
local function summons(t)
  local s = t.s
  if fleet.waiting(s) == LAST and not s.hinted and (not t.tale or s.done.party) then
    s.hinted = true
    if s.lies[LAST] == s.at then return end
    direct(t, find(t.c.places, s.lies[LAST]), true)
    return { "main.summons.last", shown(s.lies[LAST]) }
  end
  local lies, line = s.lies[BIG], "main.summons"
  if s.summoned or not earned(t) then
    lies, line = s.lies[FISHING], "main.summons.fishing"
    if s.count < EARLY or s.job or s.party or s.halvfem or s.fleet or s.expected then return end
  end
  if not lies or lies == s.at then return end
  if line == "main.summons" then s.summoned = true else s.expected = true end
  direct(t, find(t.c.places, lies), true)
  return { line, shown(lies) }
end

-- The lines of the long story in the notebook, one for each thing that is going on in it. Only in
-- a world that has all of it.
local function write_tale(t)
  local lines = tale.possible(t.c.places) and tale.notes(t.s) or {}
  for i, id in ipairs({ "paper", "paper 2", "paper 3" }) do
    if lines[i] then
      hud(t, id, lines[i][1], lines[i][2])
    elseif t.s.tale then
      forget(t, id)
    end
  end
end

-- Where the long story goes on, or nil: another thing of all that is going on in it each time they
-- are asked. The notebook gets it only when there is no JOB, whose place it would take.
local function tale_goal(t)
  local s, places = t.s, t.c.places
  if not tale.possible(places) then return end
  local here, goals, all = find(places, s.at), {}, tale.goals(s)
  for _, goal in ipairs(all) do
    local best
    for _, name in ipairs(goal.names) do
      local p = find(places, name)
      if name ~= s.at and (not best or away(here, p) < away(here, best)) then best = p end
    end
    if best or #goal.names == 0 then goals[#goals + 1] = { to = best, hint = goal.hint, hushed = goal.hushed } end
  end
  local goal = goals[(s.pointed or 0) % math.max(1, #goals) + 1]
  if not goal then return #all > 0 and tale.here or nil end
  s.pointed = (s.pointed or 0) + 1
  if not goal.to then return goal.hint end
  local line = way(t.c, s, here, goal.to, (s.regard[s.at] or 0) >= FRIEND)
  if not s.job and not goal.hushed then direct(t, goal.to, true) end
  return goal.hint and { goal.hint, go(here, goal.to), "wind." .. wind(here, goal.to) } or line
end

-- Every other time they are asked the way it is about the long story, if there is one. FIRST: it is
-- the one they begin with.
local function in_turn(t, first, other)
  local s = t.s
  s.turn = not s.turn
  return s.turn == first and tale_goal(t) or other(t)
end

local function directions(t)
  local message = summons(t)
  if message then return message end
  if earned(t) and not boat_here(t) then return direct(t, find(t.c.places, t.s.lies[BIG]), true) end
  local to = unseen(t.c.places, find(t.c.places, t.s.at))
  if not to then
    local story = tale_goal(t)
    if story then return story end
    lost_interest(t)
    return "main.seen_all"
  end
  return direct(t, to, true)
end

-- What can be done about the job here: a row's label, or nothing.
local function business(t)
  local s, job = t.s, t.s.job
  if not job then return end
  local f = favour(s, job)
  if job.back then
    return s.at == job.from and f.back or nil
  elseif f.rounds then
    return s.at ~= job.from and not job.visited[s.at] and f.row or nil
  elseif s.at == job.to then
    return job.spoiled and f.spoiled_row or f.row
  end
end

local function mentions(text, word)
  for i = 1, #text - #word + 1 do
    if text:sub(i, i + #word - 1) == word then return true end
  end
end

-- Whatever somebody mentions can be asked about from then on. TEXT is the original, so that this
-- does not hang on how a translation puts it.
local function hear(s, text)
  text = text:lower()
  s.knows = s.knows or {}
  for _, topic in ipairs(talk.topics) do
    for _, word in ipairs(topic.words) do
      if not s.knows[topic.id] and mentions(text, word) then s.knows[topic.id] = true end
    end
  end
end

-- What the notebook says of the job in hand, when it is taken up again.
local function carry(t)
  local s, job = t.s, t.s.job
  local f = favour(s, job)
  local aboard = job.back and f.found or f.aboard
  if job.spoiled then aboard = f.hurt_label or aboard end
  if aboard then hud(t, "aboard", aboard, f.counted and job.calls or 0, f.aboard_short) end
  local note = job.back and { "note.back", job.from } or f.note
  if note then hud(t, "note", note) end
end

local function put_down(t)
  t.s.job = nil
  lost_interest(t)
  forget(t, "aboard")
  forget(t, "note")
end

-- The job waits on the jetty while everybody is on the way to the party, and no older.
local function set_aside(t)
  local s = t.s
  s.offer = nil
  if not s.job then return end
  s.job.age = t.c.tick - s.job.since
  s.waiting = s.job
  put_down(t)
end

local function hand_back(t)
  local s = t.s
  if not s.waiting or s.party or s.job then return end
  s.job, s.waiting = s.waiting, nil
  s.job.since, s.job.age = t.c.tick - s.job.age, nil
  carry(t)
end

-- At a quay where the children answer, the lender stays on the radio for the handover.
local function lender(t, boat)
  if person(t.s, t.c.places, t.s.at)[1] == "who.children" then
    return (boat == BIG or boat == LAST) and "who.host" or "who.tore"
  end
end

-- The one row for the other boats that lie here, as its ID and its label: the boat itself, or a list
-- of several. Nothing when there is none.
local function other_boats(t)
  local here = fleet.at(t.s, t.s.at)
  if #here == 0 then return end
  local one = #here == 1 and here[1]
  if lender(t, one) then
    if one == BIG or one == LAST then return "call_host", "row.call_host" end
    return "call_tore", "row.call_tore"
  end
  if one then return one, fleet.rows[one] end
  return "boats", "row.another_boat"
end

-- WHO is somebody else there than the one who usually answers.
local function say(t, line, rows, who)
  local s, g = t.s, t.c.generation
  if not s.at then return end
  who = who or person(s, t.c.places, s.at)[1]
  local face = read(t.c.original, who) -- As in the cast: the portrait goes by it.
  hear(s, face .. " " .. read(t.c.original, line))
  -- The last thing said wins: the menu goes out once, at the end.
  t.menu = { { kind = "quay.say", generation = g, who = shown_as(t.c, who, 23), face = face,
               text = shown_as(t.c, line, 160), regard = s.regard[s.at] or 0 } }
  local function row(id, label)
    if id == "swap" then -- Only where there is another boat to step into.
      id, label = other_boats(t)
      if not id then return end
    elseif id == "boat" and boat_here(t) == BIG and who ~= "who.host" and lender(t, BIG) then
      id, label = "call_host", "row.call_host"
    end
    t.menu[#t.menu + 1] = { kind = "quay.row", generation = g, id = id, label = shown_as(t.c, label, 23) }
  end
  if rows then
    for _, r in ipairs(rows) do row(r.id, r.label) end
    return
  end
  local list = {}
  local function add(rid, rlabel)
    list[#list + 1] = { id = rid, label = rlabel }
  end
  local job = s.job
  local here = business(t)
  local sleep_ok = can_sleep(t)
  local night = is_night(t.c) and not t.morning
  local evening = is_evening(t.c) and not t.morning
  if here then add("business", here) end
  local id, label = tale.row(s, s.at)
  if id and not tale.possible(t.c.places) then id = nil end
  if id then add(id, label) end
  if not job then add("help", "row.help") end
  if not job and saltvika_dinghy(t) and not s.pity_asked then
    add("dinghy_joke", "row.mean_boat")
  end
  -- With two rows about boats and questions, move one row under "I wanted to ask".
  local swap, about = not job and other_boats(t) ~= nil, boat_here(t)
  local crowded = swap and about and next(s.knows)
  if swap and not (id and crowded) then add("swap") end
  if about then add("boat", about == LAST and "row.last_boat.ask" or "row.boat") end
  -- Count tail rows (ask, where/remind, give_up) so news yields room for STAY THE NIGHT.
  local tail = (next(s.knows) and 1 or 0) + ((not job or not here) and 1 or 0)
    + (job and job.from == s.at and not job.back and 1 or 0)
  if not night and (job or not id and not crowded) and (not sleep_ok or #list + tail < 4) then
    add("news", "row.news")
  end
  if next(s.knows) then add("ask", "row.ask") end
  if not job then
    if not (sleep_ok and evening and #list >= 4) then add("where", "row.where") end
  elseif not here then
    if not (sleep_ok and evening and #list >= 4) then add("remind", "row.remind") end
  end
  if job and job.from == s.at and not job.back and #list < (sleep_ok and evening and 4 or 5) then
    add("give_up", "row.give_up")
  end
  if sleep_ok and #list < 5 then add("stay_night", "row.stay_night") end
  add("bye", "row.bye")
  for _, r in ipairs(list) do row(r.id, r.label) end
end

local function where_to(t)
  local job, places = t.s.job, t.c.places
  local f, here = favour(t.s, job), find(places, t.s.at)
  if f.rounds and not job.back then
    local best -- The nearest that has not been asked. It is one of many, so it is named.
    for _, p in ipairs(places) do
      if p.people > 0 and p.name ~= here.name and p.name ~= job.from and not job.visited[p.name]
        and (not best or away(here, p) < away(here, best)) then
        best = p
      end
    end
    return best and direct(t, best, true) or f.how
  end
  local to = find(places, job.back and job.from or job.to)
  if to.name == here.name then return "main.here_already" end
  return direct(t, to, false)
end

-- TOLD is what each place says of it the next time.
local function finish(t, line, regard, told)
  local s = t.s
  if s.job.spoiled and not s.job.small then
    s.broke = s.broke or {}
    s.broke[s.job.id] = true
  end
  put_down(t)
  s.recall = s.recall or {}
  for name, words in pairs(told or {}) do s.recall[name] = words end
  for name, much in pairs(regard) do please(s, name, much) end
  s.count = s.count + 1
  fleet.settle(s, t.c.places) -- There may be one more now.
  -- The children still need to offer the trip back. Give Tore the refusal row on his call.
  if s.count == EARLY and not s.boat and not s.party and not s.halvfem and s.lies[FISHING] == s.at
    and not lender(t, FISHING) then
    say(t, line, {
      { id = FISHING, label = "row.fishing" },
      { id = "keep_dinghy", label = "row.keep_dinghy" },
      { id = "bye", label = "row.bye" }
    })
  else
    say(t, line)
  end
end

local function accept(t)
  local s = t.s
  local offer = s.offer
  s.offer = nil
  local f = favour(s, offer)
  s.job = { id = offer.id, from = offer.from, to = offer.to, small = offer.small, bulky = offer.bulky,
            since = t.c.tick, visited = {}, calls = 0 }
  if f.once then s.after[f.once] = true end
  if f.aboard then hud(t, "aboard", f.aboard, 0, f.aboard_short) end
  if f.how then lost_interest(t) end -- They were on the way to something else.
  if f.note then hud(t, "note", f.note) end
  say(t, f.how or where_to(t), { { id = "bye", label = "row.on_my_way" } })
end

local function do_business(t)
  local s, job = t.s, t.s.job
  if not business(t) then return end
  local f = favour(s, job)
  if job.back and f.answers then
    say(t, f.report, f.answers)
  elseif job.back then
    s.done[f.id] = true
    finish(t, f.done, { [job.from] = 2 }, f.after)
  elseif f.rounds then
    job.visited[s.at] = true
    job.calls = job.calls + 1
    please(s, s.at, 1)
    job.back = job.calls >= f.rounds or nil
    if f.counted then hud(t, "aboard", f.aboard, job.calls) end
    lost_interest(t)
    if job.back then
      hud(t, "note", { "note.back", job.from })
      if f.found then hud(t, "aboard", f.found) end
    end
    say(t, f.says[(job.calls - 1) % #f.says + 1])
  elseif f.answers then
    job.back = true
    lost_interest(t)
    hud(t, "note", { "note.back", job.from })
    say(t, f.question)
  else
    local from, to = job.from, job.to
    if not f.small then s.done[f.id] = true end
    finish(t, job.spoiled and f.spoiled or f.done,
      { [from] = (f.small or job.spoiled) and 1 or 2, [to] = 1 },
      job.spoiled and f.spoiled_after or f.after)
  end
end

local function answer(t, id)
  local s, job = t.s, t.s.job
  local f = job and job.back and s.at == job.from and favour(s, job)
  for _, a in ipairs(f and f.answers or {}) do
    if a.id == id then
      s.done[f.id] = true
      s.told = s.told or {}
      s.told[f.id] = id
      finish(t, a.says, a.regard, a.after)
      return
    end
  end
end

-- The things that can be asked about, under TEXT.
local function questions(t, text)
  local rows = {}
  for _, topic in ipairs(talk.topics) do
    if t.s.knows and t.s.knows[topic.id] then
      rows[#rows + 1] = { id = topic.id, label = topic.label }
    end
  end
  if boat_here(t) and other_boats(t) then
    if tale.possible(t.c.places) and tale.row(t.s, t.s.at) then
      rows[#rows + 1] = { id = "swap" }
    elseif not is_night(t.c) then
      rows[#rows + 1] = { id = "news", label = "row.news" }
    end
  end
  if can_sleep(t) and #rows < 5 then
    rows[#rows + 1] = { id = "stay_night", label = "row.stay_night" }
  end
  rows[#rows + 1] = { id = "enough", label = "row.enough" }
  say(t, text, rows)
end

-- What they answer here to a question about TOPIC, a new way each time. Nothing when it is no such
-- thing.
local function answer_about(t, topic)
  local s = t.s
  local all = talk.says[topic]
  if not all or not (s.knows and s.knows[topic]) then return end
  local known = people.villages[s.at] and all[s.at] or all.ANY
  local answers, key, only = {}, topic .. " " .. s.at, false
  for _, more in ipairs(known.after or {}) do
    local broke = s.broke and s.broke[more.story] or false
    local so = s.done[more.story]
    if more.aboard then so = s.job and s.job.id == more.story end
    if so and not (more.before and s.done[more.before]) and (not more.told or s.told and s.told[more.story] == more.told)
      and (more.broke == nil or more.broke == broke) then
      key, only = key .. " " .. more.story .. (more.aboard and "!" or ""), only or more.instead
      for _, a in ipairs(more) do answers[#answers + 1] = a end
    end
  end
  for _, a in ipairs(not only and known or {}) do answers[#answers + 1] = a end
  s.asked = s.asked or {}
  local n = s.asked[key] or 0
  s.asked[key] = (n + 1) % #answers
  tale.asked(s, s.at, topic)
  return answers[n % #answers + 1]
end

local function reply(t, topic)
  local text = answer_about(t, topic)
  if text then
    write_tale(t)
    questions(t, text)
  end
  return text
end

-- Take the boat ID, which lies here. The game may still say no: see boat.refused.
local function step_over(t, id)
  local s = t.s
  s.offer = nil -- The new boat may not carry what they asked for.
  fleet.step(s, id)
  if id == FISHING then s.halvfem = true end -- They have had her.
  t.out[#t.out + 1] = { kind = "boat.take", generation = t.c.generation, id = id }
end

local function change_boat(t, id, text, rows, who)
  local from = fleet.now(t.s)
  step_over(t, id)
  say(t, text, rows, who or lender(t, (id == BIG or id == LAST) and id or from))
end

-- The row ID of the long story. False when it is none of its rows.
local function tell(t, id)
  local s = t.s
  local scene, glad = tale.choose(s, s.at, id, function(topic) return answer_about(t, topic) end)
  if not scene then return false end
  s.offer = nil -- It may be out of date by now.
  if glad then please(s, s.at, 1) end
  write_tale(t)
  if scene.take then -- She is cast off in the big boat, with nothing else to do.
    set_aside(t)
    s.fleet = true
    if s.boat ~= BIG then
      change_boat(t, BIG, scene[1], scene[2], scene[3])
      return true
    end
  end
  if scene[4] then
    t.out[#t.out + 1] = { kind = "radio.say", generation = t.c.generation, text = shown_as(t.c, scene[4], 64) }
  end
  say(t, scene[1], scene[2], scene[3])
  return true
end

local function greet(t)
  local scene = t.tale and party.scene(t.s, t.s.at)
  if scene then return say(t, scene[1], scene[2], scene[3]) end
  local p, recalled = person(t.s, t.c.places, t.s.at), t.s.recalled
  if type(recalled) == "table" then return say(t, recalled[2], nil, recalled[1]) end
  if not recalled and not t.s.job and saltvika_dinghy(t) then
    return say(t, "main.tore.dinghy")
  end
  if not recalled and is_night(t.c) and not t.morning then
    return say(t, "main.night.greet")
  end
  say(t, recalled or (t.s.regard[t.s.at] or 0) >= FRIEND and p[3] or p[2])
end

-- What Pip says on the way in to NAME: what we came for, or else that we are known there.
local function radio(t, name)
  local s = t.s
  local job, regard = s.job, s.regard[name] or 0
  local told = t.tale and tale.pip(s, name)
  if job and not job.back and job.to == name then
    return favour(s, job).pip or "main.pip.deliver"
  elseif job and job.back and job.from == name then
    return "main.pip.back"
  elseif told then
    return told
  elseif regard >= FRIEND then
    local own = of(s, "pip", name)
    local n = (s.calls or {})[name] or 0
    if own and n % 2 == 0 then return own end
    return people.friendly[n // 2 % #people.friendly + 1]
  elseif regard > 0 then
    return people.known[(regard - 1) % #people.known + 1]
  end
end

-- Liv leaves only once. The convoy takes her from berth 1 to 2 on casting off.
-- On a restart she has already arrived. Odd sets his net farther up the sound on the return.
local function passage(t, id)
  local s, c = t.s, t.c
  if not c.story or not c.hour or is_night(c) or party.phase(s) then return end
  local job = s.job and s.job.id
  if id == "lark" then
    if s.liv and not s.done.key then
      return "lies", 2, nil, s.liv == "out" and 16 or nil
    elseif job == "clock" and s.at == "SALTVIKA" then
      return "lies", 1
    end
  elseif job == "clock" or job == "key" then
    return "lies", job == "clock" and 1 or 2, true, s.nets ~= job and 85 or nil
  end
end

local function passing(t, id)
  local s, line = t.s
  if not s.job or is_night(t.c) then return end
  if id == "lark" and s.liv == "out" and s.job.id == "clock" then
    s.liv, line = "passed", "passage.wave"
  elseif id == "sprat" and s.nets ~= s.job.id then
    line = s.job.id == "key" and s.nets == "clock" and "passage.moved" or "passage.nets"
    s.nets = s.job.id
  end
  if line then
    t.out[#t.out + 1] = { kind = "radio.say", generation = t.c.generation, text = shown_as(t.c, line, 64) }
  end
end

-- GENTLE parcels, the cake and the cod, do not take a leap. METRES is how far she flew. The seconds in
-- the air say less: a slow boat can be off a big swell for just as long, but does not throw things
-- about. Pip warns of the first of WARNS, however long, and there is time to EASE off before one counts.
-- One of BREAKS takes speed: docs/HALVFEM_BOATS_PLAN.md, HB6, has the measurements. Just after something
-- else that Pip said he would not be heard, and then he warns of the next one.
local WARNS, BREAKS, EASE, QUIET = 10, 20, 10 * SECOND, 11 * SECOND
local function leapt(t, metres)
  local s, job, now = t.s, t.s.job, t.c.tick
  if not job or job.spoiled or not favour(s, job).gentle or metres < WARNS then return end
  if not job.warned then
    if s.spoke and now - s.spoke < QUIET then return end
    job.warned, t.radio = now, "gentle.warned"
  elseif metres >= BREAKS and now - job.warned > EASE then
    job.spoiled, t.radio = true, "gentle.broken"
    hud(t, "aboard", favour(s, job).hurt_label)
  end
end

-- Let the scene and the radio know how we stand, where that has changed. SHOWN is what they know. The
-- menu needs the last places of a batch; what finds no room is told the next time.
local ROOM = 64 - 8
local function show(t)
  local s = t.s
  s.out = s.out or {}
  local hour, over = nil, nil
  if t.tale then hour, over = party.hour(s) end
  local held = hour and math.floor(hour * 100 + .5) or nil -- A state has whole numbers.
  if s.held ~= held then
    s.held = held
    t.out[#t.out + 1] = { kind = hour and "hour.hold" or "hour.release", generation = t.c.generation, hour = hour, over = over }
  end
  local held_back = by_hand(t)
  if s.wheel ~= held_back then
    s.wheel = held_back
    t.out[#t.out + 1] = { kind = held_back and "pilot.hold" or "pilot.release", generation = t.c.generation,
                          text = held_back and shown_as(t.c, held_back, 64) }
  end
  for _, id in ipairs(fleet.all) do
    local lies = s.lies[id]
    local key = lies and lies .. (fleet.known(s, id) and "!" or "")
    if s.out["lies " .. id] ~= key and #t.out < ROOM then
      s.out["lies " .. id] = key
      t.out[#t.out + 1] = { kind = "boat.lies", generation = t.c.generation, id = id, place = lies,
                            mark = lies and fleet.known(s, id) or nil }
    end
  end
  for _, boat in ipairs(boats.cast) do
    local how, berth, at_once, near
    if boat.id == "lark" or boat.id == "sprat" then
      how, berth, at_once, near = passage(t, boat.id)
    elseif t.tale then
      how, berth, at_once = scene.sails(s, boat.id)
    end
    local key = how and how .. " " .. (berth or "") .. (at_once and "!" or "") .. (near and "@" .. near or "") or nil
    if s.out[boat.id] ~= key and #t.out < ROOM then
      s.out[boat.id] = key
      t.out[#t.out + 1] = { kind = how and "boat.show" or "boat.hide", generation = t.c.generation, id = boat.id,
                            how = how, berth = berth, now = at_once, near = near }
    end
  end
  for _, all in ipairs({ scene.cast.people, scene.cast.things }) do
    for _, one in ipairs(all) do
      local due = scene.when[one.id]
      local there = due and due(s) and true or nil
      if due and s.out[one.id] ~= there and #t.out < ROOM then
        s.out[one.id] = there
        t.out[#t.out + 1] = { kind = there and "thing.show" or "thing.hide",
                              generation = t.c.generation, id = one.id }
      end
    end
  end
  -- Last, for they can wait: a game that is opened again has much to show at once.
  for _, boat in ipairs(boats.trade) do
    if not s.out[boat.id] and #t.out < ROOM then
      s.out[boat.id] = "sails"
      t.out[#t.out + 1] = { kind = "boat.show", generation = t.c.generation, id = boat.id, how = "sails" }
    end
  end
  s.shown = s.shown or {}
  -- Where they are on the way to, for the chart and for Pip, who can steer there.
  local job = s.job
  local goal = job and (job.back and job.from or job.to) or s.seek
  for _, p in ipairs(t.c.places) do
    local regard = s.regard[p.name] or 0
    local words = p.people > 0 and radio(t, p.name) or nil
    local key = regard > 0 and regard .. (words or "") or words
    if p.name == goal then key = "> " .. (key or "") end
    if s.shown[p.name] ~= key and #t.out < ROOM then
      s.shown[p.name] = key
      t.out[#t.out + 1] = { kind = "place.set", generation = t.c.generation, id = p.name,
                            regard = regard, radio = words and shown_as(t.c, words, 64),
                            goal = p.name == goal or nil }
    end
  end
end

-- MANNERS: what a village makes of the wakes that the player's boat raises by its people and boats.
-- The dinghy raises none, so all this begins with the big boat. So many times without rocking anybody
-- there are thanked for, once; -1 is somebody who is still wet, and -2 one who had thanked them. During the party all of them follow the
-- player, and nobody minds anything.
local THANKS = 3
local homes = {} -- Whose village it is, by the ID of a boat or of somebody ashore.
local everyday = require("everyday").boats
for _, list in ipairs({ boats.cast, boats.trade, everyday }) do
  for _, boat in ipairs(list) do homes[boat.id] = boat.berths[1].place end
end
local works = { lark = true, sprat = true } -- The others of boats.cast have somebody aboard after the party.
for _, list in ipairs({ boats.trade, everyday }) do
  for _, boat in ipairs(list) do works[boat.id] = true end
end
local ashore = {}
for _, one in ipairs(scene.cast.people) do homes[one.id], ashore[one.id] = one.place, true end

local function rocked(t, id, wet)
  local s, home = t.s, homes[id]
  if not home or s.party or not find(t.c.places, home) then return end
  if not works[id] and not ashore[id] and (s.out[id] or ""):sub(1, 5) ~= "sails" then return end -- An empty boat.
  local village = lived_in(t.c.places, home) -- Else there is nobody to call on afterwards.
  s.manners, t.met = s.manners or {}, t.met or {}
  local so_far = s.manners[home] or 0
  if wet then
    if village then s.manners[home] = so_far > THANKS and -2 or -1 end
    s.rude = (s.rude or 0) + 1
    t.met[home] = true
    t.radio = boats.minds[id] or (ashore[id] and "manners.quay." or "manners.boat.") .. s.rude % 3 + 1
  elseif village and s.boat and so_far >= 0 and so_far < THANKS and not t.met[home] then
    t.met[home] = true -- However many of them there are.
    s.manners[home] = so_far + 1
    t.radio = t.radio or "manners.spared." .. so_far + 1
  end
end

-- What is said about it at the next call, or nil. Beyond THANKS they have been thanked.
local function opinion(s, name)
  local so_far = s.manners and s.manners[name] or 0
  if so_far < 0 then
    s.manners[name] = so_far == -2 and THANKS + 1 or nil
    return "manners.sore." .. (s.rude or 0) % 3 + 1
  elseif so_far == THANKS then
    s.manners[name] = THANKS + 1
    please(s, name, 1)
    return "manners.thanks." .. (s.calls[name] or 0) % 3 + 1
  end
end

local function pip_says(t, line)
  if not line then return end
  t.out[#t.out + 1] = { kind = "radio.say", generation = t.c.generation, text = shown_as(t.c, line, 64) }
end

-- To the boat ID, which lies here and is theirs already.
local function swap(t, id)
  local s = t.s
  if s.party and (id == BIG or s.boat == BIG) then -- In the middle of it: see modules/party.lua.
    step_over(t, id)
    local scene = party.scene(s, s.at)
    say(t, feast[id == BIG and "resumes" or "waits"],
      scene and { { id = "where", label = "row.where" }, { id = "bye", label = feast.sail_on } }, feast.wife)
    write_tale(t)
    return
  end
  local line = id == BIG and "main.boat.big" or id == LAST and "main.boat.last" or id == OWN and "main.boat.little"
    or s.brought and s.brought[id] and "main.boat.fishing.brought" or s.halvfem and "main.boat.fishing.again" or "main.boat.fishing"
  pip_says(t, id == FISHING and "main.boat.fishing.pip" or id == OWN and "main.boat.little.pip")
  change_boat(t, id, line)
end

-- The panel where they choose between the boats HERE. WHO lends them, when it is on the radio.
local function which_boat(t, here, text, who)
  local rows = {}
  for _, id in ipairs(here) do
    rows[#rows + 1] = { id = id, label = fleet.rows[id] }
    if id == FISHING and not t.s.halvfem and not t.s.boat then
      rows[#rows + 1] = { id = "keep_dinghy", label = "row.keep_dinghy" }
    end
  end
  rows[#rows + 1] = { id = "bye", label = "row.bye" }
  say(t, text, rows, who)
end

local function called(t, name)
  local s, places = t.s, t.c.places
  s.at = name
  if s.seek == name then lost_interest(t) end
  s.calls = s.calls or {}
  s.calls[name] = (s.calls[name] or 0) + 1
  s.turn, s.pointed = nil, nil
  s.recalled = not (t.tale and party.scene(s, name)) and s.recall and s.recall[name] or nil
  if s.recalled then s.recall[name] = nil end
  if s.aside and name == "GJESTEHAVN" and not s.recalled and not s.party then
    s.recalled, s.aside = { "who.wife", "main.last.wife" }, nil
  end
  if tale.possible(places) then s.recalled = tale.called(s, name, s.recalled) end
  if not s.recalled and not s.party and lived_in(places, name) then s.recalled = opinion(s, name) end
  if s.offer and s.offer.from ~= name then s.offer = nil end
  if not lived_in(places, name) then
    t.menu = {
      { kind = "quay.say", generation = t.c.generation, who = shown_as(t.c, "who.note", 23), face = t.c.original("who.note"),
        text = shown_as(t.c, s.after and feast.gone or "main.gone_fishing", 160) },
      { kind = "quay.row", generation = t.c.generation, id = "bye", label = shown_as(t.c, "row.leave_note", 23) }
    }
    return
  end
  local message = not s.recalled and not s.party and summons(t)
  if party.phase(s) then write_tale(t) end
  if message then say(t, message) else greet(t) end
end

-- Ashore until morning. With ID, that boat lies here by then: from this very moment, so that it is in
-- one place whenever the game is left.
local function sleep(t, id)
  local s, c = t.s, t.c
  local cooled = has_hot_soup(s)
  if cooled then s.job.spoiled = true end
  t.out[#t.out + 1] = { kind = "day.sleep", generation = c.generation, hour = 7.5,
                        caption = shown_as(c, "main.sleep.caption", 64) }
  t.morning = true
  if id then fleet.bring(s, id, s.at) end
  say(t, id and brought(s, id) or cooled and "main.sleep.morning_cold" or "main.sleep.morning")
end

-- Whether they have a story here that only PLAN B can carry, and have not said so yet.
local function too_heavy(t)
  local s = t.s
  local f = s.fleet and s.boat ~= BIG and not s.offer and story(t.c, s, s.at, true)
  if not f or s.heavy == f.id then return false end
  s.heavy = f.id
  return true
end

local function selected(t, id)
  local s, c = t.s, t.c
  if not s.at or not lived_in(c.places, s.at) then return end
  local here = s.job and {} or fleet.at(s, s.at)
  for _, boat in ipairs(here) do
    if id == boat then return swap(t, id) end
  end
  if id == "news" then
    local news, n = person(s, c.places, s.at)[4], s.heard[s.at] or 0
    s.heard[s.at] = n + 1
    local told = news[n % #news + 1]
    if type(told) == "table" then say(t, told[2], nil, told[1]) else say(t, told) end
  elseif id == "ask" and s.knows then
    questions(t, of(s, "ask", s.at) or talk.ask[s.at] or talk.ask.ANY)
  elseif id == "enough" then
    say(t, talk.enough[s.at] or talk.enough.ANY)
  elseif id == "where" then
    local scene = t.tale and party.scene(s, s.at)
    if scene then -- There is only one way tonight, and she knows it.
      say(t, tale_goal(t), { { id = "bye", label = feast.sail_on } }, feast.wife)
    else
      say(t, in_turn(t, true, directions))
    end
  elseif id == "help" and s.after and not s.after.asked then
    s.after.asked = true
    say(t, feast.rather, { { id = "help", label = feast.what }, { id = "bye", label = "row.bye" } })
  elseif id == "help" and not s.job and too_heavy(t) then
    local lies = s.lies[BIG]
    if lies == s.at then
      say(t, "main.heavy.here", { { id = "help", label = "row.smaller" }, { id = "swap" }, { id = "bye", label = "row.bye" } })
    else
      direct(t, find(c.places, lies), true)
      say(t, { "main.heavy", shown(lies) },
        { { id = "help", label = "row.smaller" }, { id = "bye", label = "row.on_my_way" } })
    end
  elseif id == "help" and not s.job then
    s.offer = s.offer or wish(c, s, s.at)
    if not s.offer then
      say(t, "main.no_help")
      return
    end
    local rows = { { id = "yes", label = "row.yes" }, { id = "no", label = "row.no" } }
    if s.offer.id == "clock" and not s.pity_asked and not s.boat then
      rows = {
        { id = "yes", label = "row.yes" },
        { id = "dinghy_joke", label = "row.mean_boat" },
        { id = "no", label = "row.no" }
      }
    end
    say(t, favour(s, s.offer).ask, rows)
  elseif id == "dinghy_joke" and saltvika_dinghy(t) and not s.job then
    s.pity_asked = true
    if s.offer and s.offer.id == "clock" then
      say(t, "main.tore.bucket_offer",
        { { id = "yes", label = "row.yes" }, { id = "no", label = "row.no" } })
    else
      say(t, "main.tore.bucket")
    end
  elseif id == "boat" and boat_here(t) or id == "call_host" and boat_here(t) == BIG then
    say(t, boat_here(t) == LAST and "main.last.offer" or "main.boat.offer",
      { { id = "take", label = "row.take_boat" }, { id = "no", label = "row.no" } }, lender(t, BIG))
  elseif id == "boats" and #here > 0 then
    which_boat(t, here, "main.boat.which")
  elseif (id == "call_host" or id == "call_tore") and #here > 0 then
    local big = id == "call_host"
    which_boat(t, here, big and (here[1] == LAST and "main.boat.host.last" or "main.boat.host") or "main.boat.tore",
      big and "who.host" or "who.tore")
  elseif id == "keep_dinghy" and not s.job then
    s.expected = true -- They know where she is, and need no message.
    say(t, "main.boat.keep_dinghy", nil, lender(t, FISHING))
  elseif id == "take" and boat_here(t) == LAST then
    s.plan_a = true
    s.aside = s.at == "GJESTEHAVN" or nil
    pip_says(t, "main.last.pip")
    change_boat(t, LAST, s.done.wheel and "main.last.yours.since" or "main.last.yours")
  elseif id == "take" and boat_here(t) then
    s.fleet = true
    if s.at == "GJESTEHAVN" then -- He goes in to look for the key, and she has a word with you the next time.
      s.recall = s.recall or {}
      s.recall[s.at] = { "who.wife", "main.boat.wife" }
    end
    change_boat(t, BIG, "main.boat.yours")
  elseif id == "stay_night" and can_sleep(t) then
    if has_hot_soup(s) then
      say(t, "main.sleep.soup",
        { { id = "stay_night_confirm", label = "row.sleep_cold" }, { id = "no", label = "row.sail_on" } })
    else -- At most three boats lie elsewhere, so there is a row for each.
      local away, rows = fleet.elsewhere(s, s.at), { { id = "stay_night_confirm", label = "row.sleep_yes" } }
      for _, boat in ipairs(away) do rows[#rows + 1] = { id = "fetch_" .. boat, label = "row.fetch." .. boat } end
      rows[#rows + 1] = { id = "no", label = "row.sail_on" }
      say(t, #away > 0 and "main.sleep.offer.boats" or "main.sleep.offer", rows)
    end
  elseif id == "stay_night_confirm" and can_sleep(t) then
    sleep(t)
  elseif id:sub(1, 6) == "fetch_" and can_sleep(t) and not has_hot_soup(s) then
    for _, boat in ipairs(fleet.elsewhere(s, s.at)) do
      if id == "fetch_" .. boat then return sleep(t, boat) end
    end
  elseif id == "yes" and s.offer then
    accept(t)
  elseif id == "no" then
    say(t, "main.no_hurry")
  elseif id == "remind" and s.job then
    say(t, in_turn(t, false, where_to))
  elseif id == "give_up" and s.job then
    put_down(t)
    say(t, "main.give_up")
  elseif id == "business" then
    do_business(t)
  elseif id == "bye" then
    greet(t) -- For the next time ashore.
  elseif not tell(t, id) and not reply(t, id) then
    answer(t, id)
  end
end

-- What time, waves and a world that was baked again do to a job.
local function look_after(t)
  local s = t.s
  local job = s.job
  if not job then return end
  if not lived_in(t.c.places, job.from) or (job.to and not lived_in(t.c.places, job.to)) then
    put_down(t)
    return
  end
  local f = favour(s, job)
  if f.warm and t.c.tick - job.since > f.warm * SECOND then job.spoiled = true end
end

-- Saves from before BROKE say it only while somebody still has it to tell; else it arrived whole.
local function remember_broken(s)
  if s.broke then return end
  s.broke = {}
  for _, f in ipairs(favours.stories) do
    for name, words in pairs(s.done[f.id] and f.spoiled_after or {}) do
      if s.recall and s.recall[name] == words then s.broke[f.id] = true end
    end
  end
end

-- Where a state of version 2 has what somebody said, put the name of that line. A sentence that is
-- not in the package any more stays as it is, and is said once.
local function name_lines(c, s)
  local names = {}
  local function learn(value)
    if type(value) == "table" then
      for _, v in pairs(value) do learn(v) end
    elseif type(value) == "string" then
      local text = c.original(value, "", "", "") -- One with blanks was never kept.
      if text then names[text] = value end
    end
  end
  for _, words in ipairs({ favours, require("chapters"), require("letters") }) do learn(words) end
  learn({ "who.wife", "main.boat.wife" })
  for place, said in pairs(s.recall or {}) do
    if type(said) == "table" then
      s.recall[place] = { names[said[1]] or said[1], names[said[2]] or said[2] }
    else
      s.recall[place] = names[said] or said
    end
  end
  for _, f in ipairs(favours.small) do
    local label = c.original(f[1])
    if s.after and s.after[label] then s.after[label], s.after[f[1]] = nil, true end
  end
  for _, f in ipairs(favours.bulky) do
    local label = c.original(f[1])
    if s.after and s.after[label] then s.after[label], s.after[f[1]] = nil, true end
  end
end

return {
  free = { version = 1, boats = boats.lent, cast = scene.cast },
  -- HEARD news and REGARD by place, stories DONE, favours COUNTed, the JOB in hand, what is on
  -- OFFER, and the place the boat is AT. CALLS counts visits, RECALL holds what a place will say of
  -- the last favour (RECALLED while it does), SEEK is the place in the notebook, LOOK whether they
  -- have never seen it, BEARING how it lay from where, and SHOWN what place.set has told.
  -- A gentle JOB was WARNED at that tick: see leapt. LANGUAGE is what the notebook is written in. SUMMONED: they know of the bigger boat; FLEET: they have her; BOAT: the
  -- one they are in, nil for their own, and BEFORE the one before that by its ID. KNOWS: the topics heard of;
  -- ASKED: how often each was asked about, by village; TOLD: which answer a story got; BROKE: the
  -- stories whose parcel arrived cold or in pieces; OUT: what thing.show has brought out. TALE and
  -- the links of the long story in DONE are in modules/tale.lua, which also keeps what has been
  -- GREETED with; TURN: whether they were last asked the way in it, and POINTED: how often.
  -- PARTY, WAITING, DAWN and AFTER are in modules/party.lua, and HELD is the hour that the light is
  -- kept at, in hundredths; WHEEL: why Pip does not steer.
  -- PLAN_A: they have her; HINTED: they have heard of her; ASIDE: his wife has still a word to say about her.
  -- LIES: the place where each boat is that they are not in, and BROUGHT and FERRIED: who sailed it
  -- there (modules/fleet.lua). SPOKE: when Pip last said something for us. HALVFEM: they have
  -- had HALV FEM, and EXPECTED: they have heard where she waits; HEAVY: the story
  -- that they were last told needs PLAN B.
  -- MANNERS and RUDE are what the wakes of the player's boat have led to: see rocked.
  -- All of these may be missing: they are younger than some saves.
  init = function(c)
    return { heard = {}, regard = {}, done = {}, count = 0 }, {}
  end,
  -- Version 1 had the Swedish names of the villages, and version 2 sentences where there are the names
  -- of lines now.
  migrate = function(c, old)
    local first = c.previous_state_version == 1
    local t = { c = c, s = first and renamed.state(old) or old, out = {}, rows = {} }
    local s, job = t.s, t.s.job
    name_lines(c, s)
    if first then forget(t, "way") end -- It was a bearing from somewhere: they will gladly say it again.
    s.look = s.seek and not job or nil
    if first and s.seek then hud(t, "seek", { "note.seek", s.seek:sub(1, 14) }) end
    if first and job then carry(t) end
    return s, t.out
  end,
  update = function(c, s)
    local t = { c = c, s = s, out = {}, rows = {} }
    local closed = false
    t.tale = tale.possible(c.places)
    party.settle(s)
    fleet.settle(s, c.places)
    if s.boat == FISHING then s.halvfem = true end -- From before it was kept.
    look_after(t)
    for _, e in ipairs(c.events) do
      if e.kind == "place.called" then
        if s.liv and e.id == "BÅTVIK" then s.liv = "in" end
        called(t, e.id)
      elseif e.kind == "world.opened" then
        if s.liv then s.liv = "in" end
        s.shown, s.out, s.held, s.wheel = {}, {}, nil, nil -- Nobody has been told yet.
        if s.at then tale.left(s) end
        s.at, s.before = nil, nil
        remember_broken(s)
        write_tale(t)
        -- The notebook was kept as it read. There is little room for commands now: only if needed.
        local language = c.text("language")
        if (s.language or c.original("language")) ~= language then
          if s.job then carry(t) end
          if s.seek then write_way(t) end
        end
        s.language = language
        if s.boat then
          t.out[#t.out + 1] = { kind = "boat.take", generation = c.generation, id = s.boat }
        end
      elseif e.kind == "boat.refused" then
        fleet.back(s)
        fleet.settle(s, c.places) -- Without a place to leave it at, it is at home.
        if s.party and s.party.taking then s.party = nil end
        hand_back(t)
        if s.party then write_tale(t) end
        say(t, "main.boat.no_room", nil, lender(t, e.id ~= "own" and e.id ~= FISHING and e.id or s.boat or FISHING))
      elseif e.kind == "boat.near" then
        passing(t, e.id)
      elseif e.kind == "place.left" then
        if s.at == "SALTVIKA" and s.job and s.job.id == "clock" and s.out.lark and not s.liv then
          s.liv = "out"
        end
        s.at, s.recalled, closed = nil, nil, true
        tale.left(s)
      elseif e.kind == "quay.select" then
        selected(t, e.id)
      elseif e.kind == "wake.rocked" or e.kind == "wake.spared" then
        rocked(t, e.id, e.kind == "wake.rocked")
      elseif e.kind == "boat.leapt" then
        leapt(t, e.metres or 0)
      elseif e.kind == "boat.capsized" and s.job and favour(s, s.job).gentle and not s.job.spoiled then
        s.job.spoiled = true
        hud(t, "aboard", favour(s, s.job).hurt_label)
      end
    end
    hand_back(t)
    for _, o in ipairs(t.out) do
      if o.kind == "radio.say" then t.radio = nil end -- The story goes first.
    end
    if t.radio then
      t.out[#t.out + 1] = { kind = "radio.say", generation = c.generation, text = shown_as(c, t.radio, 64) }
    end
    for _, o in ipairs(t.out) do
      if o.kind == "radio.say" then s.spoke = c.tick end
    end
    show(t)
    if closed and not s.at then
      t.out[#t.out + 1] = { kind = "quay.close", generation = c.generation }
    else
      for _, m in ipairs(t.menu or {}) do t.out[#t.out + 1] = m end
    end
    return s, t.out
  end
}
