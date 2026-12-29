-- Who stands where in Halvfem, what they look like, and what lies around them. The game draws a
-- person or a thing only where PLACE is within 350 m, so other worlds have none of this.
-- A box is { x, y, z, wide, tall, deep, colour, lean in degrees }: x to the side, y from its
-- underside, z ahead. A person's NAME is that of modules/people.lua, whose words get the portrait.
local black, iron, grey = { 40, 38, 44 }, { 58, 60, 68 }, { 134, 134, 130 }
local white, cream, yellow = { 250, 248, 238 }, { 250, 236, 196 }, { 255, 203, 40 }
local wood, pine, rope = { 150, 106, 66 }, { 187, 142, 90 }, { 214, 190, 140 }
local red, orange, brass = { 200, 48, 38 }, { 214, 112, 58 }, { 226, 176, 60 }
local navy, blue, plaster = { 38, 54, 92 }, { 62, 116, 168 }, { 240, 238, 230 }

-- The three wharves: a corner, and the way along them in degrees. AT goes ALONG and towards the
-- WATER, and adds TURN to the way they face: 0 along, 90 to the water, 270 to the houses.
local wharves = {
  ["NORDVÅG"] = { 3535.43, -2360.55, 119.0 },
  GRYTHOLMEN = { 1261.37, 274.39, 29.4 },
  ["SKJÆRVIK"] = { 3483.53, -554.55, -178.8 }
}
local function at(place, along, water, turn, what)
  local w = wharves[place]
  local h = math.rad(w[3])
  what.place, what.y = place, 1.6
  what.x = w[1] + along * math.sin(h) + water * math.cos(h)
  what.z = w[2] - along * math.cos(h) + water * math.sin(h)
  what.heading = w[3] + turn
  return what
end

-- SIZE 1 is for people as big as everybody else.
local function chair(size, colour, seat)
  local boxes = { { 0, .42, 0, .56, .1, .54, seat or colour }, { 0, .52, -.25, .56, .7, .08, colour } }
  for x = -1, 1, 2 do
    for z = -1, 1, 2 do boxes[#boxes + 1] = { x * .22, 0, z * .2, .08, .42, .08, colour } end
  end
  for _, b in ipairs(boxes) do
    for i = 1, 6 do b[i] = b[i] * size end
  end
  return boxes
end

local function with(boxes, more)
  for _, b in ipairs(more) do boxes[#boxes + 1] = b end
  return boxes
end

-- A picture of a cod, lying down in the frame. MIDDLE is the colour of what is not cod.
local function picture(x, y, wide, middle)
  local h = wide * .5
  return {
    { x, y, 0, wide, h, .08, wood }, { x, y + .05, .05, wide - .1, h - .1, .06, cream },
    { x - wide * .2, y + h * .3, .09, wide * .2, h * .4, .06, orange },
    { x, y + h * .28, .09, wide * .24, h * .44, .06, middle },
    { x + wide * .2, y + h * .34, .09, wide * .2, h * .3, .06, orange },
    { x + wide * .33, y + h * .24, .09, wide * .08, h * .5, .06, orange },
    { x - wide * .24, y + h * .5, .13, .06, .06, .04, black }
  }
end

local people = {
  -- Large, red-cheeked and yellow-booted, with a rag. She faces the cod.
  at("NORDVÅG", 41.3, .5, 180, { id = "ingrid", name = "BIG INGRID", manner = "polishes", size = 1.35,
    coat = { 206, 52, 60 }, trousers = navy, skin = { 226, 172, 140 }, wide = 1.45, tall = 1.16,
    head = {
      { 0, .22, -.02, .4, .16, .38, { 236, 196, 92 } }, { 0, .06, -.17, .4, .22, .08, { 236, 196, 92 } },
      { 0, .36, -.06, .2, .16, .2, { 236, 196, 92 } }, -- Hair, and a bun.
      { -.1, .19, .15, .05, .06, .03, black }, { .1, .19, .15, .05, .06, .03, black },
      { -.11, .09, .15, .08, .06, .02, { 226, 110, 96 } }, { .11, .09, .15, .08, .06, .02, { 226, 110, 96 } },
      { 0, .12, .16, .07, .08, .06, { 218, 146, 118 } }, { 0, .04, .15, .12, .03, .02, { 160, 40, 44 } } },
    body = {
      { 0, 1.05, .01, .78, .09, .46, white }, { 0, 1.27, .01, .78, .09, .46, white }, -- Stripes.
      { 0, .5, .2, .66, .56, .08, { 236, 226, 200 } }, -- An apron.
      { -.22, 0, .04, .32, .34, .38, yellow }, { .22, 0, .04, .32, .34, .38, yellow } },
    hand = { { 0, -.12, .1, .3, .16, .1, white } } }),

  -- Thin and white, with a hat like a chimney and a ladle. He faces the boats.
  at("GRYTHOLMEN", 41.6, 1.1, 90, { id = "cook", name = "THE COOK", manner = "stirs", size = 1.35,
    coat = white, trousers = { 92, 110, 128 }, skin = { 224, 178, 146 }, wide = .92, tall = 1.06,
    head = {
      { 0, .32, 0, .34, .2, .34, white }, { 0, .5, 0, .46, .24, .44, white }, -- The hat.
      { -.08, .2, .15, .05, .05, .03, black }, { .08, .2, .15, .05, .05, .03, black },
      { -.09, .27, .15, .1, .03, .03, { 92, 60, 40 } }, { .09, .27, .15, .1, .03, .03, { 92, 60, 40 } },
      { 0, .11, .17, .07, .1, .08, { 222, 140, 118 } },
      { -.09, .06, .16, .14, .05, .05, { 92, 60, 40 } }, { .09, .06, .16, .14, .05, .05, { 92, 60, 40 } } },
    body = {
      { 0, .42, .14, .46, .72, .08, { 240, 128, 70 } }, -- An apron, and where the soup has been.
      { .1, .66, .19, .12, .1, .02, { 250, 196, 92 } }, { 0, 1.28, .1, .32, .12, .2, { 146, 200, 172 } } },
    hand = { { 0, -.1, .05, .06, .86, .06, { 150, 156, 164 } },
      { .04, .72, .12, .28, .2, .26, { 150, 156, 164 } }, { .04, .9, .12, .2, .04, .2, { 250, 196, 92 } } } }),

  -- All in black, with dark hair, a blanket and a stick. He faces the water, from his step.
  at("SKJÆRVIK", 42.6, -.9, 90, { id = "halvard", name = "OLD HALVARD", manner = "practises", size = 1.35,
    coat = { 52, 50, 56 }, trousers = { 74, 66, 60 }, skin = { 206, 160, 126 },
    head = {
      { 0, .3, 0, .36, .1, .36, black }, { 0, .3, .2, .3, .05, .16, black }, -- A cap.
      { 0, .1, -.15, .34, .24, .08, { 74, 46, 32 } },
      { -.16, .1, 0, .05, .22, .22, { 74, 46, 32 } }, { .16, .1, 0, .05, .22, .22, { 74, 46, 32 } },
      { -.08, .18, .15, .05, .05, .03, black }, { .08, .18, .15, .05, .05, .03, black },
      { 0, .24, .15, .27, .04, .04, { 74, 46, 32 } }, { 0, .1, .17, .08, .11, .08, { 194, 138, 108 } },
      { 0, -.08, .1, .32, .13, .16, { 74, 46, 32 } }, { 0, .04, .16, .14, .02, .02, { 120, 60, 50 } } },
    body = {
      { 0, 1.22, .02, .6, .12, .4, yellow }, -- Somebody knitted that scarf, and he wears it.
      { .16, .86, .16, .12, .36, .06, yellow } },
    hand = { { 0, -.95, .04, .07, 1.02, .07, wood }, { 0, .02, .1, .07, .08, .24, wood } } })
}

local things = {
  -- NORDVÅG. The cod hangs there already: this is the middle of it, a little paler than the rest.
  at("NORDVÅG", 35.4, 0, 0, { id = "patch", boxes = {
    { 0, 6.3, .35, 2.02, 1.5, 1.35, { 232, 158, 116 } }, { 0, 4.72, .35, 1.8, 1.34, 1.35, plaster },
    { 1.0, 6.9, -.1, .08, .5, .5, plaster }, { -1.0, 6.7, .7, .08, .4, .4, plaster } } }),
  at("NORDVÅG", 35.4, 0, 0, { id = "show", boxes = { -- A rope to stand behind, and a bucket.
    { 1.75, 0, -2.6, .16, 1.05, .16, brass }, { 1.75, 0, 0, .16, 1.05, .16, brass },
    { 1.75, 0, 2.6, .16, 1.05, .16, brass }, { 1.75, .8, -1.3, .08, .1, 2.5, red },
    { 1.75, .8, 1.3, .08, .1, 2.5, red },
    { -.9, 0, 5.2, .5, .5, .5, blue }, { -.9, .5, 5.2, .42, .08, .42, white } } }),
  at("NORDVÅG", 38.9, 0, 0, { id = "ladder", boxes = { -- To the tail. Nobody touches the tail.
    { -.3, 0, .5, .1, 5.2, .1, pine, -12 }, { .3, 0, .5, .1, 5.2, .1, pine, -12 },
    { 0, .8, .92, .6, .08, .1, pine }, { 0, 1.6, .76, .6, .08, .1, pine },
    { 0, 2.4, .58, .6, .08, .1, pine }, { 0, 3.2, .42, .6, .08, .1, pine },
    { 0, 4.0, .24, .6, .08, .1, pine } } }),
  -- What it says on the sign that she puts up for somebody honest: COD, PARTLY.
  at("NORDVÅG", 44.6, .9, 90, { id = "partly", hidden = true, boxes = with({
    { -.8, 0, -.06, .14, 1.2, .14, wood }, { .8, 0, -.06, .14, 1.2, .14, wood } },
    picture(0, 1, 2.2, plaster)) }),

  -- GRYTHOLMEN. The good chair, and the bowls of all those who have not come.
  at("GRYTHOLMEN", 44.2, .3, 90, { id = "good chair", boxes = with(chair(1.7, blue, red), {
    { 0, 2.06, -.42, 1.1, .16, .18, brass }, { 0, .9, 0, .8, .14, .74, { 246, 150, 138 } } }) }),
  at("GRYTHOLMEN", 45.9, -.9, 90, { id = "bowls", boxes = {
    { 0, .72, 0, 2.6, .1, .8, pine }, { -1.1, 0, 0, .12, .72, .6, wood }, { 1.1, 0, 0, .12, .72, .6, wood },
    { -.95, .82, .1, .34, .16, .34, white }, { -.48, .82, .1, .34, .16, .34, white },
    { 0, .82, .1, .34, .16, .34, white }, { .48, .82, .1, .34, .16, .34, white },
    { .95, .82, .1, .34, .16, .34, white } } }),
  at("GRYTHOLMEN", 45.9, -.9, 90, { id = "your bowl", hidden = true, boxes = { -- With a name in it.
    { 0, .98, .1, .3, .08, .3, { 248, 170, 70 } }, { .2, .98, .1, .05, .3, .05, iron } } }),
  -- The bell from Kirkevik, the wrong way up over its own fire.
  at("GRYTHOLMEN", 33.3, 1.1, 0, { id = "bell", hidden = true, boxes = {
    { -.8, 0, 0, .14, 2.6, .14, wood }, { .8, 0, 0, .14, 2.6, .14, wood }, { 0, 2.5, 0, 1.9, .14, .14, wood },
    { 0, .05, 0, .6, .3, .6, orange }, { 0, .5, 0, .5, .3, .5, brass }, { 0, .8, 0, .8, .4, .8, brass },
    { 0, 1.2, 0, 1.1, .16, 1.1, { 246, 204, 96 } }, { 0, 1.34, 0, .92, .06, .92, { 248, 170, 70 } },
    { -.62, 1.3, 0, .05, 1.2, .05, iron }, { .62, 1.3, 0, .05, 1.2, .05, iron } } }),

  -- SKJÆRVIK. His step, his chair, and tar enough for a church.
  at("SKJÆRVIK", 42.6, -1.0, 90, { id = "his chair", boxes = with(chair(1.35, { 122, 92, 66 }), {
    { 1.6, 0, .5, 1.2, .34, 1, grey } }) }),
  at("SKJÆRVIK", 45.9, -1.0, 90, { id = "tar", boxes = {
    { -.55, 0, 0, .8, 1.0, .8, black }, { .5, 0, .05, .8, 1.0, .8, black }, { 0, 1.0, 0, .8, 1.0, .8, black },
    { -.55, .2, 0, .86, .1, .86, yellow }, { .5, .2, .05, .86, .1, .86, yellow },
    { 0, 1.2, 0, .86, .1, .86, yellow }, { 1.2, 0, .3, .3, .36, .3, iron }, { 1.2, .3, .3, .08, .7, .08, pine } } }),
  at("SKJÆRVIK", 44.1, -.5, 90, { id = "his bowl", hidden = true, boxes = { -- Empty.
    { 0, .34, 0, .5, .14, .5, white }, { 0, .46, 0, .72, .2, .72, white },
    { 0, .65, 0, .56, .03, .56, { 196, 190, 180 } }, { .26, .6, 0, .07, .5, .07, iron, 20 } } }),
  at("SKJÆRVIK", 40.1, -1.7, 90, { id = "photographs", hidden = true, boxes = with( -- Framed. TWO.
    picture(-.75, .5, 1.3, orange), picture(.75, .5, 1.3, orange)) })
}

-- When the hidden ones come out, of the state S.
local when = {
  partly = function(s) return s.told and s.told.cod == "truth" end,
  photographs = function(s) return s.told and s.told.cod == "lie" end,
  ["his bowl"] = function(s) return s.done.soup end,
  ["your bowl"] = function(s) return (s.regard.GRYTHOLMEN or 0) >= 3 end,
  bell = function(s) return s.done.bell end
}

-- These islands are Norwegian. The harbour master's wife came for a weekend in 1974, from the
-- country next door, and has a flag of her own beside his, a little lower. They stand at the end of
-- the longest jetty. The rest are the villages' own flags, over their wharves and at their doors.
local norway = { { 186, 12, 47 }, { 255, 255, 255 }, { 0, 32, 91 } }
local sweden = { { 0, 82, 147 }, { 0, 82, 147 }, { 255, 205, 0 } }
local function flies(country, place, x, z, more)
  local f = { place = place, x = x, y = 1.6, z = z, field = country[1], edge = country[2],
              cross = country[3] }
  for k, v in pairs(more or { reach = 340 }) do f[k] = v end
  return f
end
local flags = {
  flies(norway, "SALTVIKA", 0, 0),
  flies(norway, "HAVNHOLMEN", 2320, -624),
  flies(norway, "KIRKEVIK", 2976, 656),
  flies(norway, "NORDVÅG", 3488, -2368),
  flies(norway, "GRYTHOLMEN", 1280, 288),
  flies(norway, "SKJÆRVIK", 3456, -496),
  flies(norway, "GJESTEHAVN", 3767.5, -2164.9, { tall = 8, size = 2.4 }),
  flies(sweden, "GJESTEHAVN", 3772.0, -2167.7, { tall = 6.4, size = 2 })
}

return { cast = { people = people, things = things, flags = flags }, when = when }
