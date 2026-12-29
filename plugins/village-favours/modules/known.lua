-- The long story from the box under the postman's bed until everybody is ready for a party. It
-- goes on where modules/tale.lua stops, and has the same kind of functions. The words are in
-- modules/letters.lua, and what people say of it all afterwards in modules/changed.lua.
--
-- A LINK can be closed AT a place once those that it comes AFTER are, and is then a story DONE:
--   letters         the postman has handed over the other six
--   read PLACE      they have read theirs, and a good chair is on the quay
--   delivered       all seven have been read
--   bowls           somebody has told of Halvard's seven bowls
--   ate, cook, laugh, margin, allowed    the cod: Halvard, the cook, Ingrid, Ragna, Halvard
--   lamp, wheel, goodnight, blessing     the lamp: Agda, the harbour master, Agda, the vicar
--   ready           all of that. The second party can begin.
-- s.tale.up is true while Halvard stands up straight, and s.tale.asleep while Agda sleeps.
local words = require("letters")
local ROD = "SILDVIK"
local SEVEN = { "SALTVIKA", "HAVNHOLMEN", "KIRKEVIK", "NORDVÅG", "GRYTHOLMEN", "SKJÆRVIK", "FISKEVÆR" }

-- A place offers one of them at a time: the first here that is open there.
local LINKS = { { id = "letters", at = ROD, after = {} } }
for _, at in ipairs(SEVEN) do
  LINKS[#LINKS + 1] = { id = "read", at = at, after = { "letters" } }
end
for _, link in ipairs({
  { id = "ate", at = "SKJÆRVIK", after = { "bowls", "read SKJÆRVIK" } },
  { id = "cook", at = "GRYTHOLMEN", after = { "ate" } },
  { id = "laugh", at = "NORDVÅG", after = { "cook" } },
  { id = "margin", at = "FISKEVÆR", after = { "laugh" } },
  { id = "allowed", at = "SKJÆRVIK", after = { "laugh" } },
  { id = "lamp", at = "HAVNHOLMEN", after = { "read HAVNHOLMEN" } },
  { id = "wheel", at = "GJESTEHAVN", after = { "lamp" } },
  { id = "goodnight", at = "HAVNHOLMEN", after = { "wheel" } },
  { id = "blessing", at = "KIRKEVIK", after = { "wheel" } }
}) do LINKS[#LINKS + 1] = link end
-- Four of them tell of the bowls, when they have read or whenever they are asked.
for _, at in ipairs({ "SALTVIKA", "HAVNHOLMEN", "KIRKEVIK", "FISKEVÆR" }) do
  LINKS[#LINKS + 1] = { id = "bowls", at = at, after = { "read " .. at } }
end

local known = {}

local function key(link) return link.id == "read" and "read " .. link.at or link.id end

local function open(s, link)
  if s.done[key(link)] then return false end
  for _, before in ipairs(link.after) do
    if not s.done[before] then return false end
  end
  return true
end

-- The links that are open, in order.
local function all_open(s)
  local out = {}
  for _, link in ipairs(LINKS) do
    if open(s, link) then out[#out + 1] = link end
  end
  return out
end

local function close(s, id)
  s.done[id] = true
  local delivered, ready = true, s.done.margin and s.done.allowed and s.done.goodnight and s.done.blessing
  for _, at in ipairs(SEVEN) do delivered = delivered and s.done["read " .. at] end
  s.done.delivered = delivered or nil
  s.done.ready = delivered and ready or nil
end

function known.called(s, at, said)
  s.tale.up = nil
  if at == "HAVNHOLMEN" then s.tale.asleep = nil end
  if said then return said end
  local best
  for _, g in ipairs(words.greetings) do
    if g[2] == at and s.done[g[1]] then best = g end
  end
  if not best then return end
  local told = best[1] .. " " .. at
  s.greeted = s.greeted or {}
  if s.greeted[told] then return end
  s.greeted[told] = true
  return best[3]
end

function known.left(s)
  s.tale.up = nil
end

function known.row(s, at)
  for _, link in ipairs(LINKS) do
    if link.at == at and open(s, link) then return "tale_" .. link.id, words.labels[link.id] end
  end
end

-- The scene of modules/chapters.lua that follows on the row ID, and whether it closed a link.
function known.choose(s, at, id)
  local panel = words.panels[at] and words.panels[at][id]
  if not panel then return end
  s.tale.up = panel.up
  s.recall = s.recall or {}
  if panel.next then -- For whoever does not stay to hear it.
    local other = words.panels[at][panel.next]
    s.recall[at] = { other.who, other[1] }
  elseif panel.who then
    s.recall[at] = nil
  end
  local id = panel.sets == "read" and "read " .. at or panel.sets
  local first = id and not s.done[id]
  if id then close(s, id) end
  if panel.sets == "goodnight" then s.tale.asleep = true end
  local text = panel[1]
  return { type(text) == "function" and text(s) or text, panel[2], panel.who, panel.pip }, first
end

-- They tell of the bowls among the other questions, too.
function known.asked(s, at, topic)
  if topic ~= "halvard" then return end
  for _, link in ipairs(LINKS) do
    if link.id == "bowls" and link.at == at and s.done["read " .. at] then close(s, "bowls") end
  end
end

local function left_over(s)
  local n = 0
  for _, at in ipairs(SEVEN) do n = n + (s.done["read " .. at] and 0 or 1) end
  return n
end

-- The lines in the notebook: the letters', the cod's and the lamp's.
function known.notes(s)
  local d, n = s.done, words.notes
  if not d.letters then return { { n.letters } } end
  local letters = left_over(s)
  local cod = d.laugh and (not d.margin and not d.allowed and n.both or not d.margin and n.margin or not d.allowed and n.allowed)
    or not d.laugh and (d.cook and n.laugh or d.ate and n.cook or d.bowls and n.ate or letters == 0 and n.bowls)
  local lamp = d.wheel and (not d.goodnight and not d.blessing and n.two or not d.goodnight and n.goodnight or not d.blessing and n.blessing)
    or not d.wheel and (d.lamp and n.wheel or d["read HAVNHOLMEN"] and n.lamp)
  return { letters > 0 and { n.read, letters } or nil, cod and { cod } or nil, lamp and { lamp } or nil }
end

-- Where it goes on, one thing at a time: { NAMES, of which the nearest will do, HINT }.
function known.goals(s)
  local goals, by = {}, {}
  if s.done.ready then return { { names = {}, hint = words.hints.ready } } end
  for _, link in ipairs(all_open(s)) do
    if link.id ~= "bowls" or s.done.delivered then -- Until then, the letters lead there.
      local goal = by[link.id]
      if not goal then
        goal = { names = {}, hint = words.hints[link.id] }
        by[link.id], goals[#goals + 1] = goal, goal
      end
      goal.names[#goal.names + 1] = link.at
    end
  end
  return goals
end

function known.pip(s, name)
  if name == "HAVNHOLMEN" and s.tale.asleep then return words.asleep end
  for _, link in ipairs(LINKS) do
    if link.at == name and open(s, link) then return words.pip[link.id] and words.pip[link.id][name] end
  end
end

known.here = words.here
return known
