-- Where the boats that the player can have lie. Each of them is in one place: the player is in it
-- (s.boat), or it lies where s.lies says until the player comes for it, or has it brought while they
-- sleep.
--
-- A boat that is to lie somewhere else, whoever sailed it, is only a new place in s.lies: main.lua
-- tells the game, which finds it a berth there.
local OWN, FAST, BIG, LAST = "own", "fishing", "plan_b", "plan_a"
local fleet = { OWN = OWN, FAST = FAST, BIG = BIG, LAST = LAST, all = { OWN, FAST, BIG, LAST } }
-- So many favours, and HALV FEM and PLAN B can be had; and PLAN A where there is no cod to wait for.
fleet.EARLY, fleet.EARNED, fleet.LATE = 2, 5, 8
fleet.rows = { [OWN] = "row.own_boat", [FAST] = "row.fishing", [BIG] = "row.big_boat", [LAST] = "row.last_boat" }

-- Where each lies until somebody has moved it, and in a world without that village: the one with the
-- most people, or the NTH.
local HOME = { [OWN] = "SALTVIKA", [FAST] = "SALTVIKA", [BIG] = "GJESTEHAVN", [LAST] = "GJESTEHAVN" }
local NTH = { [OWN] = 1, [FAST] = 1, [BIG] = 2, [LAST] = 2 }

local function home(places, id)
  local lived = {}
  for i, p in ipairs(places) do
    if p.people > 0 then
      if p.name == HOME[id] then return p.name end
      lived[#lived + 1] = { p.name, p.people, i }
    end
  end
  table.sort(lived, function(a, b) return a[2] > b[2] or a[2] == b[2] and a[3] < b[3] end)
  local found = lived[math.min(NTH[id], #lived)]
  return found and found[1]
end

-- The one they are in.
function fleet.now(s) return s.boat or OWN end

-- Whether there is such a boat yet, for anybody to see. PLAN A comes out when the cod has arrived in
-- Gjestehavn: STORY says whether it ever can in this world. She is for somebody who has had PLAN B.
local function is_there(s, id, story)
  if id == LAST then
    if s.plan_a then return true end
    return s.fleet and (s.done.exhibition or not story and s.count >= fleet.LATE) or false
  end
  return id ~= BIG or s.fleet or s.done.rung or s.count >= fleet.EARNED or false
end

-- Whether the player can take it without being asked first.
function fleet.may(s, id)
  if id == BIG then return s.fleet or false end
  if id == LAST then return s.plan_a or false end
  return id == OWN or s.fleet or s.count >= fleet.EARLY
end

-- Give every boat its one place. A save from when they could be had anywhere has none, and a world
-- that was baked again may have lost some: then it lies at home.
function fleet.settle(s, places)
  local lies, lived = s.lies or {}, {}
  for _, p in ipairs(places) do lived[p.name] = p.people > 0 end
  local story = lived["NORDVÅG"] and lived.GJESTEHAVN
  for _, id in ipairs(fleet.all) do
    if id == fleet.now(s) or not is_there(s, id, story) then
      lies[id] = nil
    elseif not lived[lies[id] or ""] then
      lies[id] = home(places, id)
    end
  end
  s.lies = lies
end

-- Step over to ID here, and leave the other.
function fleet.step(s, id)
  s.before, s.lies[fleet.now(s)] = fleet.now(s), s.at
  s.boat, s.lies[id] = id ~= OWN and id or nil, nil
  if s.brought then s.brought[id] = nil end
end

-- The game had no room for that: back as it was.
function fleet.back(s)
  s.lies[fleet.now(s)] = s.at
  s.boat, s.before = s.before ~= OWN and s.before or nil, nil
  s.lies[fleet.now(s)] = nil
end

-- Those that lie at the quay AT, and can be taken.
function fleet.at(s, at)
  local ids = {}
  for _, id in ipairs(fleet.all) do
    if s.lies and s.lies[id] == at and fleet.may(s, id) then ids[#ids + 1] = id end
  end
  return ids
end

-- Those that the night fisher can bring to the quay AT while the player sleeps: what lies elsewhere
-- and is theirs. HALV FEM is one of them only when they have had her, for nobody else dares to start her.
function fleet.elsewhere(s, at)
  local ids = {}
  for _, id in ipairs(fleet.all) do
    if s.lies[id] and s.lies[id] ~= at and fleet.may(s, id) and (id ~= FAST or s.halvfem) then ids[#ids + 1] = id end
  end
  return ids
end

-- He has: now ID lies there, and nowhere else. BROUGHT until they step into it, and FERRIED is how
-- often he has brought each.
function fleet.bring(s, id, at)
  s.lies[id] = at
  s.brought, s.ferried = s.brought or {}, s.ferried or {}
  s.brought[id], s.ferried[id] = true, (s.ferried[id] or 0) + 1
end

-- The one that waits for them to come and ask the harbour master: PLAN B first, and then PLAN A. Or nil.
function fleet.waiting(s)
  if s.job then return end
  if not s.fleet then return s.count >= fleet.EARNED and s.lies[BIG] and BIG or nil end
  return not s.plan_a and s.lies[LAST] and LAST or nil
end

-- Whether the chart shows it: once they know of it. Nobody can miss PLAN A.
function fleet.known(s, id)
  return fleet.may(s, id) or id == BIG and s.summoned or id == LAST
end

return fleet
