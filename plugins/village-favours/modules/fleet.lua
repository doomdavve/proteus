-- Where the boats that the player can have lie. Each of them is in one place: the player is in it
-- (s.boat), or it lies where s.lies says until the player comes for it. Nobody brings it anywhere.
--
-- A boat that is to lie somewhere else, whoever sailed it, is only a new place in s.lies: main.lua
-- tells the game, which finds it a berth there.
local OWN, FAST, BIG = "own", "fishing", "plan_b"
local fleet = { OWN = OWN, FAST = FAST, BIG = BIG, all = { OWN, FAST, BIG } }
fleet.EARLY, fleet.EARNED = 2, 5 -- So many favours, and HALV FEM and PLAN B can be had.
fleet.rows = { [OWN] = "row.own_boat", [FAST] = "row.fishing", [BIG] = "row.big_boat" }

-- Where each lies until somebody has moved it, and in a world without that village: the one with the
-- most people, or the NTH.
local HOME = { [OWN] = "SALTVIKA", [FAST] = "SALTVIKA", [BIG] = "GJESTEHAVN" }
local NTH = { [OWN] = 1, [FAST] = 1, [BIG] = 2 }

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

-- Whether there is such a boat yet, for anybody to see.
local function is_there(s, id)
  return id ~= BIG or s.fleet or s.done.rung or s.count >= fleet.EARNED or false
end

-- Whether the player can take it without being asked first.
function fleet.may(s, id)
  if id == BIG then return s.fleet or false end
  return id == OWN or s.fleet or s.count >= fleet.EARLY
end

-- Give every boat its one place. A save from when they could be had anywhere has none, and a world
-- that was baked again may have lost some: then it lies at home.
function fleet.settle(s, places)
  local lies, lived = s.lies or {}, {}
  for _, p in ipairs(places) do lived[p.name] = p.people > 0 end
  for _, id in ipairs(fleet.all) do
    if id == fleet.now(s) or not is_there(s, id) then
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

-- Whether the chart shows it: once they know of it.
function fleet.known(s, id)
  return fleet.may(s, id) or id == BIG and s.summoned or false
end

return fleet
