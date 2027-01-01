-- What modules/cast.lua and modules/chairs.lua are put together from: colours, the places along the
-- wharves, and shapes that are used more than once.
-- A box is { x, y, z, wide, tall, deep, colour, lean in degrees }: x to the side, y from its
-- underside, z ahead.
local colours = {
  black = { 40, 38, 44 }, iron = { 58, 60, 68 }, grey = { 134, 134, 130 },
  white = { 250, 248, 238 }, cream = { 250, 236, 196 }, yellow = { 255, 203, 40 },
  wood = { 150, 106, 66 }, pine = { 187, 142, 90 },
  red = { 200, 48, 38 }, orange = { 214, 112, 58 }, brass = { 226, 176, 60 },
  navy = { 38, 54, 92 }, blue = { 62, 116, 168 }, plaster = { 240, 238, 230 },
  paper = { 226, 224, 212 }, feather = { 214, 220, 224 }
}

-- The wharves and jetties: a corner, and the way along them in degrees. AT goes ALONG and towards
-- the WATER, and adds TURN to the way they face: 0 along, 90 to the water, 180 back, 270 to the houses.
-- UP is how far above the planks they are.
local wharves = {
  ["NORDVÅG"] = { 3535.43, -2360.55, 119.0 },
  GRYTHOLMEN = { 1261.37, 274.39, 29.4 },
  ["SKJÆRVIK"] = { 3483.53, -554.55, -178.8 },
  SALTVIKA = { -27.51, 99.45, 8.1 },
  HAVNHOLMEN = { 2278.28, -495.09, 59.2 },
  KIRKEVIK = { 3068.15, 778.04, 154.2 },
  GJESTEHAVN = { 3765.62, -2165.72, 58.5 }, -- The longest jetty, from its end.
  ["FISKEVÆR"] = { 2122.37, -324.45, 108.0 },
  SILDVIK = { 4420.57, 2813.47, 1.1 }, -- The same.
  SEILHAVN = { 4089.6, 2976, 0 } -- From the shore out along the pier; the jetties are to the water side.
}
local function at(place, along, water, turn, what)
  local w = wharves[place]
  local h = math.rad(w[3])
  what.place, what.y, what.up = place, 1.6 + (what.up or 0), nil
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

-- A pair of eyes, and a nose of the colour NOSE.
local function face(nose, more)
  return with({ { -.08, .19, .15, .05, .05, .03, colours.black }, { .08, .19, .15, .05, .05, .03, colours.black },
                { 0, .1, .17, .07, .1, .08, nose } }, more)
end

-- The same person as ONE, as they are after something has happened: what CHANGES says is different.
local function like(one, changes)
  local out = {}
  for k, v in pairs(one) do out[k] = v end
  for k, v in pairs(changes) do out[k] = v end
  return out
end

return { colours = colours, at = at, chair = chair, with = with, face = face, like = like }
