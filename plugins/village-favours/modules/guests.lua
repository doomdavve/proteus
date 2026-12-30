-- What there is to see of the second party: who is on the quays with a chair, who comes along in which
-- boat, and the table made of doors. modules/party.lua has the rules, and modules/feast.lua the panels
-- that SINCE goes by. Everybody here is somebody from modules/cast.lua at another time, or one of
-- the others, who never say anything.
local boxes, chairs, party = require("boxes"), require("chairs"), require("party")
local c, at, chair, with, face, like = boxes.colours, boxes.at, boxes.chair, boxes.with, boxes.face, boxes.like
local black, iron, grey, white, cream, yellow = c.black, c.iron, c.grey, c.white, c.cream, c.yellow
local wood, pine, red, orange, brass = c.wood, c.pine, c.red, c.orange, c.brass
local navy, blue, paper = c.navy, c.blue, c.paper
local HOST, lamplight, skin = "GJESTEHAVN", { 255, 224, 130 }, { 226, 176, 146 }

-- The same boxes somewhere else.
local function moved(list, x, y, z)
  local out = {}
  for i, b in ipairs(list) do
    out[i] = { b[1] + x, b[2] + y, b[3] + z, b[4], b[5], b[6], b[7], b[8], b[9] }
  end
  return out
end

local function lamp(x, y, z)
  return { { x, y, z, .3, .06, .3, iron }, { x, y + .06, z, .24, .34, .24, lamplight, 0, "glows" },
    { x, y + .4, z, .3, .08, .3, iron } }
end

-- Somebody who only sits there, in their good COAT and a hat or none, seen from any side. Their
-- seat is at 0.
local function sitter(x, y, z, coat, hat, facing)
  local f = facing or 1
  return { { x, y, z, .56, .8, .38, coat }, { x, y, z + .28 * f, .5, .24, .42, navy },
    { x, y + .8, z, .4, .4, .4, skin }, { x, y + 1.14, z - .03 * f, .46, .16, .46, hat or { 104, 72, 46 } },
    { x - .1, y + 1.0, z + .2 * f, .06, .07, .03, black }, { x + .1, y + 1.0, z + .2 * f, .06, .07, .03, black } }
end

local people, things, when = {}, {}, {}
local function person(who, due)
  who.hidden = true
  people[#people + 1], when[who.id] = who, due
end
local function thing(what, due)
  what.hidden = true
  things[#things + 1], when[what.id] = what, due
end
local function aboard(boat, x, y, z, heading, what)
  what.aboard, what.x, what.y, what.z, what.heading = boat, x, y, z, heading
  what.place = nil
  return what
end

-- On the way in PLAN B, from the village AT until they step ashore.
local function comes(name)
  return function(s)
    local phase = party.phase(s)
    return phase == "out" and s.party.got[name] or phase == "table" and not party.since(s, "ashore")
  end
end
local function seated(first, last)
  return function(s) return party.since(s, first) and not party.since(s, last or "morning") end
end

-- The others, out on the quays in their good clothes. Each has a chair, and none sits down.
local coats = { { 122, 74, 118 }, { 60, 104, 112 }, { 164, 84, 60 }, { 84, 100, 62 }, { 74, 82, 128 } }
local hats = {
  { { 0, .3, 0, .5, .07, .5, navy }, { 0, .36, 0, .34, .18, .34, navy } },
  { { 0, .28, -.02, .38, .12, .38, { 186, 120, 60 } }, { 0, .04, -.17, .38, .3, .08, { 186, 120, 60 } } },
  { { 0, .3, 0, .58, .06, .58, cream }, { 0, .35, 0, .34, .12, .34, cream }, { .16, .38, .1, .14, .14, .14, red } }
}
for i, spot in ipairs({
  { "SALTVIKA", 49.9, .9 }, { "SALTVIKA", 46.6, .8 }, { "HAVNHOLMEN", 35.0, .9 }, { "KIRKEVIK", 32.4, 1.1 },
  { "KIRKEVIK", 36.0, 1.2 }, { "NORDVÅG", 44.0, 1.2 }, { "NORDVÅG", 49.0, .9 }, { "GRYTHOLMEN", 39.4, 1.1 },
  { "GRYTHOLMEN", 48.4, .9 }, { "SKJÆRVIK", 36.2, .9 }, { "FISKEVÆR", 14.8, .9 }
}) do
  local name, coat = spot[1], coats[i % #coats + 1]
  person(at(name, spot[2], spot[3], 90, { id = "other " .. i, name = "ONE OF THE OTHERS", size = 1.35,
    manner = i % 3 == 0 and "waits" or "stands", coat = coat, trousers = navy, skin = skin,
    wide = i % 2 == 0 and 1.1 or .95, tall = 1 + (i % 4) * .03, head = face({ 216, 134, 112 }, hats[i % #hats + 1]),
    body = with(moved(chair(.95, i % 2 == 0 and pine or blue, cream), .78, .34, .2), { { 0, .98, .17, .16, .1, .06, red } }) }),
    function(s)
      local phase = party.phase(s)
      return phase == "rung" or phase == "out" and not s.party.got[name]
    end)
end

local bell = { { 0, 0, 0, .42, .24, .42, brass }, { 0, .22, 0, .66, .3, .66, brass }, { 0, .5, 0, .86, .12, .86, { 246, 204, 96 } },
  { 0, .56, 0, .7, .08, .7, { 248, 170, 70 } } }
local pot = { { 0, 0, 0, .7, .5, .7, iron }, { 0, .46, 0, .8, .1, .8, iron }, { 0, .52, 0, .64, .06, .64, { 248, 170, 70 } } }

-- What the cast ALL of modules/cast.lua gives: people by id, the FISH in two parts, and its rosa and piano.
return function(one, fish, patch, rosa, piano)
  local PLAN = "plan_b"
  local tore, cook, agda, vicar, wife = one.tore, one.cook, one.agda, one.vicar, one["his wife"]
  local ingrid, ragna, halvard, postman = one["ingrid seated"], one.ragna, one["halvard upright"], one.postman

  -- PLAN B. The wheelhouse is in the middle, and she stands before it, where she can see the islands.
  person(aboard(PLAN, -.72, 1.0, 3.75, 20, like(wife, { id = "wife aboard" })), function(s)
    return party.phase(s) == "out" or party.phase(s) == "table" and not party.since(s, "ashore")
  end)
  local mittens = { { 0, -.12, .08, .22, .22, .22, red } }
  person(aboard(PLAN, -.72, .55, -1.35, 180, like(cook, { id = "cook aboard", manner = "sits", hand = mittens })), comes("GRYTHOLMEN"))
  person(aboard(PLAN, .8, .55, -1.3, 180, like(tore, { id = "tore aboard", manner = "sits" })), comes("SALTVIKA"))
  person(aboard(PLAN, .85, .55, -4.0, 0, like(agda, { id = "agda aboard", manner = "sits", hand = {},
    body = with({ { 0, .52, .24, .54, .42, .6, agda.coat }, { 0, 1.34, .02, .4, .14, .34, red } }, lamp(0, .95, .42)) })),
    comes("HAVNHOLMEN"))
  person(aboard(PLAN, -.75, .62, -4.1, 0, like(vicar, { id = "vicar aboard", manner = "sits" })), comes("KIRKEVIK"))
  thing(aboard(PLAN, -.72, .85, -2.05, 0, { id = "bell aboard", sinks = .06, boxes = bell }), function(s)
    return s.done.bell and comes("GRYTHOLMEN")(s)
  end)
  thing(aboard(PLAN, -.72, .85, -2.05, 0, { id = "pot aboard", sinks = .04, boxes = pot }), function(s)
    return not s.done.bell and comes("GRYTHOLMEN")(s)
  end)
  local small = {}
  for i, b in ipairs(rosa) do
    if b[1] < 1 then small[#small + 1] = { b[1] * .62, b[2] * .62, b[3] * .62, b[4] * .62, b[5] * .62, b[6] * .62, b[7] } end
  end
  thing(aboard(PLAN, .72, 1.0, 3.6, 0, { id = "rosa aboard", sinks = .06, boxes = small }), function(s)
    return comes(s.done.cow and "HAVNHOLMEN" or "SALTVIKA")(s)
  end)
  local upright = {}
  for i = 2, #piano do -- Without the planks that it stands on in the moss, and the gull.
    if piano[i][1] < 1.2 and i < 14 then upright[#upright + 1] = piano[i] end
  end
  thing(aboard(PLAN, 0, .75, -3.1, 180, { id = "piano aboard", sinks = .12, boxes = upright }), function(s)
    return s.done.piano and comes("KIRKEVIK")(s)
  end)

  -- The other boats. Big Ingrid has one to herself, and Ragna is fishing.
  person(aboard("ingrid's boat", 0, .1, -.6, 0, like(ingrid, { id = "ingrid afloat", manner = "waits", body = one.ingrid.body })), comes("NORDVÅG"))
  person(aboard("ragna's boat", 0, .1, -.6, 0, like(ragna, { id = "ragna afloat", manner = "stands" })), comes("FISKEVÆR"))
  person(aboard("halvard's boat", 0, .2, -.2, 180, like(one.halvard, { id = "halvard afloat", manner = "rows",
    hand = { { 0, -.1, .5, .07, .07, 2.6, pine }, { 0, -.16, 1.8, .24, .04, .6, pine } } })), seated("serve", "tar"))
  person(aboard("postman's boat", 0, .2, -.5, 0, like(postman, { id = "postman afloat", manner = "stands" })), seated("music", "himself"))
  for i, crew in ipairs({
    { "tore's boat", "SALTVIKA", coats[1], yellow }, { "his brother's boat", "SALTVIKA", yellow, coats[3] },
    { "agda's boat", "HAVNHOLMEN", coats[2], white }, { "the soup boat", "GRYTHOLMEN", { 246, 150, 138 }, cream },
    { "the other soup boat", "GRYTHOLMEN", coats[4], white }, { "the church boat", "KIRKEVIK", black, coats[5] },
    { "the grass boat", "NORDVÅG", coats[3], red }, { "the black boat", "SKJÆRVIK", black, coats[4] },
    { "ingrid's boat", nil, coats[5], yellow }, { "ragna's boat", nil, coats[1], white } -- Only afterwards.
  }) do
    local two = with(sitter(0, .55, -1.05, crew[3], hats[i % 3 + 1][1][7]), sitter(0, .55, .35, crew[4]))
    with(two, moved(chair(.95, i % 2 == 0 and pine or red, cream), 0, .9, 1.35)) -- With a chair of their own.
    thing(aboard(crew[1], 0, 0, 0, 0, { id = "crew " .. i, boxes = two }), function(s)
      return s.done.party and not s.dawn or crew[2] and comes(crew[2])(s)
    end)
  end

  -- The table: eleven doors along the longest jetty, a lamp for each two, and bowls.
  local middle, table_top = 25.3, 1.12
  local colours = { red, blue, white, { 96, 140, 96 }, yellow, pine }
  local doors = {}
  local function put(along, water, up, list) with(doors, moved(list, middle - along, up, water)) end
  for i = 1, 11 do
    local along = 13.6 + 2.12 * (i - .5)
    put(along, .35, table_top, { { 0, 0, 0, 2.02, .09, 1.05, colours[i % #colours + 1] }, { .78, .09, .3, .1, .05, .1, brass } })
    if i % 2 == 1 then put(along, .35, 0, { { 0, 0, 0, .14, table_top, .8, wood } }) end
  end
  thing(at(HOST, middle, 0, 90, { id = "doors", boxes = doors }), seated("come"))

  local lit = {}
  for i = 0, 6 do
    local along = ({ 14.4, 17.3, 21.3, 27.9, 32.3, 35.8, 10.9 })[i + 1]
    with(lit, moved(lamp(0, 0, 0), middle - along, i == 6 and 2.5 or table_top + .09, i == 6 and .6 or .1))
  end
  for _, along in ipairs({ 6.4, 13.4, 37.3 }) do -- And three on poles, so that it can be seen from the sea.
    with(lit, moved({ { 0, 0, 0, .12, 3.5, .12, wood }, { 0, 3.5, 0, .5, .08, .5, iron }, { 0, 3.58, 0, .42, .5, .42, lamplight, 0, "glows" },
      { 0, 4.08, 0, .5, .1, .5, iron } }, middle - along, 0, -1.5))
  end
  thing(at(HOST, middle, 0, 90, { id = "lamps", boxes = lit }), seated("come", "late"))

  -- Everybody is on somebody else's chair. The seats are Ragna's, Ingrid's and so on in the order
  -- of the chairs of modules/chairs.lua, by the village that each one was in.
  local good = {}
  for _, t in ipairs(chairs.things) do
    if t.id:sub(1, 6) == "chair " then good[t.place] = t.boxes end
  end
  local seats, back = {}, -1.15
  local function seat(along, list, colour)
    with(seats, moved(list, middle - along, 0, back))
    with(seats, moved({ { 0, 0, 0, .34, .12, .34, white }, { 0, .1, 0, .28, .04, .28, { 248, 170, 70 } } }, middle - along, table_top + .09, .55))
  end
  local plain = chair(1.7, pine, cream)
  local places = { wife = 14.8, last = 16.6, vicar = 18.4, ragna = 20.2, ingrid = 22.0, tore = 28.3, cook = 30.1, agda = 31.9,
    halvard = 33.7, pip = 35.5 }
  seat(places.wife, plain)
  seat(places.last, plain)
  seat(places.vicar, good["FISKEVÆR"])
  seat(places.ragna, good["NORDVÅG"])
  seat(places.ingrid, good["SKJÆRVIK"])
  seat(places.tore, good.SALTVIKA)
  seat(places.cook, good.GRYTHOLMEN)
  seat(places.agda, good.HAVNHOLMEN)
  seat(places.halvard, good.KIRKEVIK)
  seat(places.pip, plain)
  -- His name, and Pip, who is a radio.
  with(seats, moved({ { 0, 2.32, -.34, 1.0, .34, .05, white }, { -.3, 2.4, -.3, .1, .2, .04, black }, { -.08, 2.4, -.3, .1, .2, .04, black },
    { .14, 2.4, -.3, .1, .2, .04, black }, { .34, 2.4, -.3, .1, .2, .04, black } }, middle - places.halvard, 0, back))
  with(seats, moved({ { 0, .88, 0, .9, .62, .4, { 176, 60, 50 } }, { -.2, 1.0, .19, .36, .36, .04, cream }, { .24, 1.22, .19, .22, .12, .04, lamplight, 0, "glows" },
    { .24, 1.02, .19, .12, .12, .05, black }, { .36, 1.5, 0, .04, .9, .04, iron } }, middle - places.pip, 0, back))
  -- The others are at the far end, and a few have their backs to the water.
  for i, along in ipairs({ 37.4, 39.0, 40.6 }) do
    with(seats, moved(chair(1.5, colours[i], cream), middle - along, 0, back))
    with(seats, sitter(middle - along, .8, back, coats[i], hats[i][1][7]))
  end
  with(seats, moved({ { 0, 0, 0, 4.6, table_top, .9, pine } }, middle - 39, 0, .3))
  thing(at(HOST, middle, 0, 90, { id = "seats", boxes = seats }), seated("ashore"))

  local function sits(id, who, along, first, last, seat_at, more)
    local what = like(who, { id = id, manner = "sits" })
    what = like(what, more or {})
    person(at(HOST, along, back + .12, 90, like(what, { up = (seat_at or .9) - .52 })), seated(first, last))
  end
  sits("wife at table", wife, places.wife, "ashore")
  sits("vicar at table", vicar, places.vicar, "ashore", "music")
  sits("ragna at table", ragna, places.ragna, "ashore")
  sits("ingrid at table", ingrid, places.ingrid, "ashore", "dance", .9, { body = one.ingrid.body })
  sits("tore at table", tore, places.tore, "ashore")
  sits("agda at table", agda, places.agda, "ashore", nil, 1.06, { hand = {} })
  sits("halvard at table", halvard, places.halvard, "name", "dance")
  sits("postman at table", postman, places.last, "sit")
  person(at(HOST, places.cook, back + .1, 90, like(cook, { id = "cook at table" })), seated("ashore"))
  person(at(HOST, 12.4, -.5, 90, like(halvard, { id = "halvard landed", hand = { { 0, -.62, 0, .42, .42, .42, black }, { 0, -.46, 0, .46, .08, .46, yellow } } })), seated("tar", "name"))
  person(at(HOST, 12.2, .3, 180, like(postman, { id = "postman landed" })), seated("himself", "sit"))
  person(at(HOST, 5.4, -.4, 90, like(halvard, { id = "halvard dancing", manner = "dances" })), seated("dance", "late"))
  person(at(HOST, 7.4, -.4, 90, like(one.ingrid, { id = "ingrid dancing", manner = "dances", hand = {} })), seated("dance", "late"))
  person(at(HOST, 3.0, -.5, 0, like(vicar, { id = "vicar playing", manner = "conducts" })), seated("music"))

  -- On the table. The bell stands beside the cook, and the cod lies in the middle, partly.
  thing(at(HOST, places.cook - .9, .3, 0, { id = "soup", boxes = moved(bell, 0, table_top + .09, 0) }), function(s) return s.done.bell and seated("ashore")(s) end)
  thing(at(HOST, places.cook - .9, .3, 0, { id = "soup in a pot", boxes = moved(pot, 0, table_top + .09, 0) }), function(s) return not s.done.bell and seated("ashore")(s) end)
  local function little(list, z)
    local out, k = {}, .46
    for i, b in ipairs(list) do
      out[i] = { b[1] * k, (b[2] - 4.4) * k + table_top + .1, b[3] * k + (z or 0), b[4] * k, b[5] * k, b[6] * k, b[7], b[8] }
    end
    return out
  end
  local card = { { .52, table_top + .1, 0, .05, .5, .9, cream }, { .55, table_top + .32, 0, .03, .1, .6, black }, { .55, table_top + .18, 0, .03, .08, .4, black } }
  thing(at(HOST, 25.2, .35, 0, { id = "cod at table", boxes = with(little(with(fish(true, true), patch())), card) }), function(s)
    return not (s.broke and s.broke.exhibition) and seated("ashore")(s)
  end)
  thing(at(HOST, 25.2, .35, 0, { id = "cod in two parts", boxes = with(with(little(fish(true, false), -.5), little(fish(false, true), .45)), {
    { 0, table_top + .1, .1, .6, .36, .7, { 200, 140, 80 } }, { 0, table_top + .46, .1, .4, .1, .5, { 226, 180, 120 } } }) }), function(s)
    return s.broke and s.broke.exhibition and seated("ashore")(s)
  end)
  thing(at(HOST, places.halvard + .2, -2.0, 90, { id = "tar at table", boxes = {
    { .9, 0, 0, .7, .9, .7, black }, { .9, .2, 0, .76, .1, .76, yellow }, { .9, .9, 0, .08, .5, .08, pine, 20 } } }), seated("tar"))
  thing(at(HOST, 1.6, -.6, 58, { id = "piano on the jetty", boxes = moved(upright, 0, -.1, 0) }), seated("ashore"))

  -- Where the boats of modules/boats.lua are: how, in which berth, and whether at once.
  -- Once the player has left Gjestehavn they begin to visit each other, and never stop.
  local routed = {}
  for _, boat in ipairs(require("boats").cast) do
    routed[boat.id] = boat.id ~= "halvard's boat" and boat.id ~= "postman's boat"
  end
  local function sails(s, id)
    local phase = party.phase(s)
    if not phase then return end
    local wrong = phase == "over" or party.since(s, "morning")
    if wrong and routed[id] and not s.dawn and phase == "over" then return "sails" end
    if wrong then return "lies", 3, true end
    if id == "postman's boat" then
      if not party.since(s, "music") then return end
      return "lies", party.since(s, "dance") and 2 or 1, party.since(s, "himself") or not party.since(s, "dance")
    elseif id == "halvard's boat" then
      if not party.since(s, "serve") then return "lies", 3 end
      return "lies", party.since(s, "tore") and 2 or 1, party.since(s, "tar") or not party.since(s, "tore")
    end
    if phase == "table" then return "lies", 2, party.since(s, "seen") end -- Whoever has not found the way by then.
    -- With everybody fetched they know where it is, and go to their jetties once the player is there.
    if phase == "out" and party.count(s) == 7 then return "follows", 2 end
    for _, boat in ipairs(require("boats").cast) do
      if boat.id == id and phase == "out" and s.party.got[boat.berths[1].place] then return "follows" end
    end
    return "lies", 1
  end

  return { people = people, things = things, when = when, sails = sails }
end
