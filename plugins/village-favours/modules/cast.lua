-- Who stands where in Halvfem, what they look like, and what lies around them. The game draws a
-- person or a thing only where PLACE is within 350 m, so other worlds have none of this.
-- A person's NAME is that of modules/people.lua, whose words get the portrait. modules/boxes.lua says
-- what a box is, and modules/chairs.lua has what comes out in chapter 7 of the story, and
-- modules/guests.lua the party of chapter 8.
local boxes, chairs = require("boxes"), require("chairs")
local guests, party = require("guests"), require("party")
local c, at, chair, with, face, like = boxes.colours, boxes.at, boxes.chair, boxes.with, boxes.face, boxes.like
local black, iron, grey, white, cream, yellow = c.black, c.iron, c.grey, c.white, c.cream, c.yellow
local wood, pine, red, orange, brass = c.wood, c.pine, c.red, c.orange, c.brass
local navy, blue, plaster, paper = c.navy, c.blue, c.plaster, c.paper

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

-- The biggest cod ever landed, as the world draws it in Nordvåg: its FRONT, its BACK or both.
local spot, gum = { 176, 82, 44 }, { 150, 40, 44 }
local function fish(front, back)
  local boxes = {}
  local function part(z, thick, tall, along)
    with(boxes, { { 0, 6.4 - tall * .1, z, thick, tall * .6, along, orange },
                  { 0, 6.4 - tall * .5, z, thick * .9, tall * .4, along, cream } })
  end
  local function spots(z, thick, tall)
    for s = -1, 1, 2 do
      boxes[#boxes + 1] = { s * thick / 2, 6.4 + tall * .15, z + .2, .1, tall * .2, .6, spot }
    end
  end
  if front then
    part(-2.7, 1.6, 2.7, 2.1)
    part(-.6, 1.9, 3.4, 2.2)
    spots(-.6, 1.9, 3.4)
    with(boxes, { { 0, 8, -.4, .34, 1.3, 2, spot }, -- A fin, lips, a mouth and a beard.
      { 0, 6.6, -4, 1.3, .9, .8, orange }, { 0, 5.2, -3.9, 1.2, .5, .8, cream },
      { 0, 5.7, -3.8, .9, .9, .2, gum }, { 0, 4.3, -3.7, .16, .9, .16, cream } })
    for s = -1, 1, 2 do
      with(boxes, { { s * .84, 6.85, -3, .2, 1.1, 1.1, white }, { s * .97, 7.1, -3.15, .12, .55, .5, black } })
    end
  end
  if back then
    part(1.5, 1.4, 2.4, 2.1)
    part(3.1, .8, 1.2, 1.3)
    spots(1.5, 1.4, 2.4)
    with(boxes, { { 0, 7.5, 1.8, .34, .9, 1.2, spot }, { 0, 4.7, 4.3, .36, 3.8, 1.1, orange } })
  end
  return boxes
end

-- The middle of it, a little paler than the rest.
local function patch()
  return { { 0, 6.3, .35, 2.02, 1.5, 1.35, { 232, 158, 116 } }, { 0, 4.72, .35, 1.8, 1.34, 1.35, plaster },
    { 1.0, 6.9, -.1, .08, .5, .5, plaster }, { -1.0, 6.7, .7, .08, .4, .4, plaster } }
end

-- The man in Sildvik, with or without his rod.
local function postman(what)
  local straw = { 190, 160, 110 }
  local whole = { hidden = true, size = 1.35, coat = { 168, 40, 46 }, trousers = { 48, 56, 78 },
    skin = { 222, 172, 140 }, tall = 1.04,
    head = face({ 216, 134, 112 }, {
      { 0, .32, 0, .42, .14, .42, { 48, 56, 78 } }, { 0, .27, 0, .37, .07, .37, red }, { 0, .27, .22, .32, .04, .16, black },
      { 0, .33, .22, .12, .1, .03, yellow }, { 0, .05, -.16, .34, .22, .08, straw },
      { -.14, -.02, .13, .06, .14, .06, straw }, { .14, -.02, .13, .06, .14, .06, straw },
      { 0, -.04, .13, .26, .07, .08, straw } }),
    body = {
      { 0, 1.0, .02, .56, .08, .34, yellow }, { -.36, .56, -.02, .16, .4, .5, { 132, 88, 54 } }, -- His bag.
      { -.37, .76, -.02, .17, .2, .52, { 112, 72, 44 } }, { -.14, 1.0, .16, .09, .36, .04, { 132, 88, 54 } },
      { -.2, 0, .04, .27, .5, .34, { 72, 92, 66 } }, { .2, 0, .04, .27, .5, .34, { 72, 92, 66 } } } }
  for k, v in pairs(what) do whole[k] = v end
  return whole
end

-- Large, red-cheeked and yellow-booted, with a rag. She faces the cod.
local ingrid = at("NORDVÅG", 41.3, .5, 180, { id = "ingrid", name = "BIG INGRID", manner = "polishes", hidden = true, size = 1.35,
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
  hand = { { 0, -.12, .1, .3, .16, .1, white } } })

-- All in black, with dark hair, a blanket and a stick. He faces the water, from his step.
local halvard = at("SKJÆRVIK", 42.6, -.9, 90, { id = "halvard", name = "OLD HALVARD", manner = "practises", hidden = true, size = 1.35,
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

-- Tall and thin in lighthouse blue, with white hair and the lamp. She raises it to every boat.
local agda = at("HAVNHOLMEN", 39.2, 1.2, 90, { id = "agda", name = "AGDA, LIGHTHOUSE KEEPER", manner = "stirs", hidden = true, size = 1.35,
  coat = { 30, 116, 134 }, trousers = { 30, 116, 134 }, skin = { 232, 188, 160 }, wide = .84, tall = 1.14,
  head = face({ 220, 160, 134 }, {
    { 0, .28, -.03, .36, .14, .36, white }, { 0, .04, -.17, .36, .3, .08, white },
    { -.17, .06, -.02, .06, .28, .26, white }, { .17, .06, -.02, .06, .28, .26, white },
    { 0, .38, -.08, .16, .16, .16, white }, { 0, .05, .15, .1, .03, .02, { 170, 70, 70 } } }),
  body = {
    { 0, .16, 0, .52, .66, .42, { 30, 116, 134 } }, { 0, .16, 0, .56, .09, .46, white }, -- A long skirt.
    { 0, 1.34, .02, .4, .14, .34, red }, { -.1, 1.0, .17, .1, .36, .05, red } },
  hand = { { 0, -.6, .06, .34, .08, .34, iron }, { 0, -.52, .06, .26, .34, .26, { 255, 232, 130 } },
    { 0, -.18, .06, .36, .08, .36, iron }, { 0, -.1, .06, .05, .1, .05, iron },
    { -.15, -.52, .21, .04, .34, .04, iron }, { .15, -.52, .21, .04, .34, .04, iron } } })

local people = {
  -- And when she has laughed, in the good chair. Her boots are out in front.
  ingrid,
  like(ingrid, at("NORDVÅG", 46.8, .55, 90, { id = "ingrid seated", manner = "sits", up = .16,
    body = {
      { 0, 1.05, .01, .78, .09, .46, white }, { 0, 1.27, .01, .78, .09, .46, white },
      { 0, .84, .24, .62, .12, .56, { 236, 226, 200 } }, { 0, .5, .5, .6, .4, .05, { 236, 226, 200 } },
      { -.22, .2, .42, .32, .3, .42, yellow }, { .22, .2, .42, .32, .3, .42, yellow } } })),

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

  -- As he is, and for as long as it takes to say one thing: quite straight, and without a stick.
  halvard,
  like(halvard, at("SKJÆRVIK", 42.6, .1, 90, { id = "halvard upright", manner = "stands", tall = 1.08, hand = {} })),

  -- Oilskins and a sou'wester, and the cook's brown eyebrows. He is telling the fish something.
  at("SALTVIKA", 52, .6, 90, { id = "tore", name = "TORE, FISHERMAN", manner = "chats", size = 1.35,
    coat = yellow, trousers = { 196, 142, 40 }, skin = { 218, 164, 130 }, wide = 1.12,
    head = face({ 222, 140, 118 }, {
      { 0, .3, 0, .4, .16, .4, yellow }, { 0, .27, -.06, .56, .06, .6, yellow }, { 0, .18, -.27, .44, .12, .16, yellow },
      { -.09, .25, .15, .1, .03, .04, { 92, 60, 40 } }, { .09, .25, .15, .1, .03, .04, { 92, 60, 40 } },
      { 0, -.05, .13, .3, .13, .1, { 150, 116, 84 } } }),
    body = {
      { 0, .42, .02, .7, .34, .44, yellow }, { 0, .7, .17, .08, .6, .04, { 196, 142, 40 } }, -- The coat's skirt.
      { -.2, 0, .04, .28, .36, .36, { 62, 84, 70 } }, { .2, 0, .04, .28, .36, .36, { 62, 84, 70 } } },
    hand = { { 0, -.1, .1, .16, .2, .16, { 62, 116, 168 } } } }), -- His mug. It is from Tuesday.

  -- Awake, and for the afternoon: in the good chair, with the cat, who has always slept there.
  agda,
  like(agda, at("HAVNHOLMEN", 36.9, .35, 90, { id = "agda asleep", manner = "sleeps", up = .55, hand = {},
    body = {
      { 0, .52, .24, .54, .42, .6, { 30, 116, 134 } }, { 0, .46, .5, .56, .09, .12, white },
      { 0, 1.34, .02, .4, .14, .34, red }, { -.1, 1.0, .17, .1, .36, .05, red },
      { 0, .94, .32, .46, .2, .3, c.grey }, { .22, 1.02, .4, .2, .18, .18, c.grey }, -- Grey, one ear, proud.
      { .28, 1.18, .4, .06, .1, .06, c.grey }, { -.26, .96, .42, .1, .08, .3, c.grey } } })),

  -- A black gown and a ruff as wide as his shoulders. He is waving. Or conducting.
  at("KIRKEVIK", 34.4, 1.1, 90, { id = "vicar", name = "THE VICAR", manner = "conducts", size = 1.35,
    coat = { 44, 42, 48 }, trousers = { 44, 42, 48 }, skin = { 236, 192, 164 }, wide = .96, tall = 1.08,
    head = face({ 226, 146, 126 }, {
      { -.17, .08, -.03, .07, .2, .26, { 214, 206, 196 } }, { .17, .08, -.03, .07, .2, .26, { 214, 206, 196 } },
      { 0, .08, -.16, .36, .2, .08, { 214, 206, 196 } },
      { -.09, .26, .15, .1, .03, .03, { 214, 206, 196 } }, { .09, .26, .15, .1, .03, .03, { 214, 206, 196 } },
      { 0, .04, .15, .08, .05, .02, { 150, 60, 60 } }, -- He is on an O.
      { 0, -.1, .02, .74, .06, .66, white }, { 0, -.04, .02, .6, .05, .54, { 226, 224, 216 } } }),
    body = {
      { 0, .12, 0, .62, .72, .5, { 44, 42, 48 } }, { 0, .2, .26, .1, 1.1, .03, { 66, 62, 72 } } },
    hand = { { 0, .02, .1, .04, .5, .04, white, 40 } } }),

  -- Short, wide and in uniform. He has found out about towels.
  at("GJESTEHAVN", 10.6, 1.2, 90, { id = "harbour master", name = "THE HARBOUR MASTER", manner = "waits", size = 1.35,
    coat = navy, trousers = navy, skin = { 232, 176, 146 }, wide = 1.34, tall = .9,
    head = face({ 230, 130, 112 }, {
      { 0, .34, 0, .5, .12, .48, white }, { 0, .28, 0, .4, .08, .4, navy }, { 0, .27, .24, .34, .04, .14, black },
      { 0, .3, .21, .1, .1, .03, brass }, -- The cap.
      { 0, .05, .16, .3, .07, .07, { 196, 120, 52 } }, { -.16, .08, .15, .07, .07, .06, { 196, 120, 52 } },
      { .16, .08, .15, .07, .07, .06, { 196, 120, 52 } } }),
    body = {
      { -.12, .72, .2, .06, .06, .03, brass }, { .12, .72, .2, .06, .06, .03, brass },
      { -.12, .88, .2, .06, .06, .03, brass }, { .12, .88, .2, .06, .06, .03, brass },
      { -.12, 1.04, .2, .06, .06, .03, brass }, { .12, 1.04, .2, .06, .06, .03, brass },
      { -.42, 1.12, 0, .2, .07, .3, brass }, { .42, 1.12, 0, .2, .07, .3, brass },
      { -.46, .5, .06, .1, .55, .4, white }, { -.46, .56, .06, .12, .07, .42, blue } } }), -- A towel.

  -- In her coat, with her handbag. She came for a weekend.
  at("GJESTEHAVN", 13.4, .5, 90, { id = "his wife", name = "HIS WIFE", manner = "stands", size = 1.35,
    coat = { 214, 160, 84 }, trousers = { 92, 62, 52 }, skin = { 240, 196, 168 }, wide = .94, tall = 1.08,
    head = face({ 232, 164, 142 }, {
      { 0, .29, -.02, .38, .12, .38, blue }, { 0, .02, -.16, .4, .3, .1, blue },
      { -.17, .02, .0, .07, .3, .3, blue }, { .17, .02, .0, .07, .3, .3, blue }, { 0, -.06, .08, .2, .08, .2, blue },
      { 0, .29, .15, .28, .05, .05, { 236, 200, 110 } }, { 0, .04, .15, .12, .03, .02, { 190, 50, 60 } } }),
    body = {
      { 0, .34, 0, .62, .5, .42, { 214, 160, 84 } }, { 0, .34, .21, .04, .95, .03, { 150, 104, 52 } },
      { 0, .8, 0, .6, .08, .4, { 150, 104, 52 } }, { 0, 1.2, .04, .44, .14, .4, cream } },
    hand = { { 0, -.42, .02, .14, .28, .4, { 140, 40, 52 } }, { 0, -.14, .02, .04, .14, .22, { 140, 40, 52 } } } }),

  -- An apron, spectacles, a pencil and a book in which everything is written down.
  at("FISKEVÆR", 5.4, .9, 90, { id = "ragna", name = "RAGNA, FISH BUYER", manner = "chats", size = 1.35,
    coat = { 66, 128, 84 }, trousers = { 70, 74, 82 }, skin = { 224, 176, 146 }, wide = 1.2, tall = .98,
    head = face({ 212, 150, 122 }, {
      { 0, .29, -.03, .38, .12, .36, { 120, 124, 132 } }, { 0, .05, -.17, .36, .28, .08, { 120, 124, 132 } },
      { 0, .2, -.26, .2, .2, .16, { 120, 124, 132 } }, { .19, .22, .03, .04, .05, .34, yellow }, -- The pencil.
      { -.08, .16, .16, .13, .11, .02, white }, { .08, .16, .16, .13, .11, .02, white }, { 0, .21, .17, .3, .03, .02, black },
      { -.08, .18, .175, .05, .05, .02, black }, { .08, .18, .175, .05, .05, .02, black },
      { 0, .04, .15, .16, .02, .02, { 120, 50, 50 } } }),
    body = {
      { 0, .3, .2, .58, .96, .05, white }, { 0, .5, .23, .3, .2, .03, { 214, 222, 226 } },
      { -.18, 0, .04, .28, .3, .36, white }, { .18, 0, .04, .28, .3, .36, white } },
    hand = { { 0, .0, .14, .34, .06, .44, { 120, 44, 40 } }, { 0, .06, .14, .3, .03, .4, cream } } }),

  -- He has a cap with a brass horn on it, and a rod. He only came out for an hour.
  at("SILDVIK", .9, .2, 180, postman({ id = "man with a rod", name = "A MAN WITH A ROD", manner = "fishes",
    hand = { { 0, -.9, 1.15, .06, 3.4, .06, pine, 55 }, { 0, -.12, .12, .12, .16, .12, iron },
      { 0, -2.5, 2.54, .03, 4.3, .03, white }, { 0, -2.6, 2.54, .16, .22, .16, red } } })),
  -- And when he has put it down, trying out on the herring how to say it.
  at("SILDVIK", .9, .2, 180, postman({ id = "postman", name = "THE POSTMAN", manner = "chats" }))
}

local things = {
  -- NORDVÅG. The cod hangs there already, in the world itself, until it goes on tour. Then there
  -- are only the hooks, and what they clear is not drawn.
  at("NORDVÅG", 35.4, 0, 0, { id = "patch", hidden = true, boxes = patch() }),
  at("NORDVÅG", 35.4, 0, 0, { id = "hooks", hidden = true, clears = { 0, 4, .2, 3.4, 6.5, 10.4 }, boxes = {
    { 0, 5.3, 0, .34, .34, 5, wood }, { 0, 4.3, -1.1, .06, 1, .06, iron }, { 0, 4.3, 1.1, .06, 1, .06, iron },
    { 0, 4.2, -1.3, .1, .1, .5, iron }, { 0, 4.2, .9, .1, .1, .5, iron },
    { 0, 4.3, -1.5, .1, .34, .1, iron }, { 0, 4.3, .7, .1, .34, .1, iron } } }),
  at("NORDVÅG", 35.4, 0, 0, { id = "show", boxes = { -- A rope to stand behind, and a bucket.
    { 1.75, 0, -2.6, .16, 1.05, .16, brass }, { 1.75, 0, 0, .16, 1.05, .16, brass },
    { 1.75, 0, 2.6, .16, 1.05, .16, brass }, { 1.75, .8, -1.3, .08, .1, 2.5, red },
    { 1.75, .8, 1.3, .08, .1, 2.5, red },
    { -.9, 0, 5.2, .5, .5, .5, blue }, { -.9, .5, 5.2, .42, .08, .42, white } } }),
  at("NORDVÅG", 38.9, 0, 0, { id = "ladder", hidden = true, boxes = { -- To the tail. Nobody touches the tail.
    { -.3, 0, .5, .1, 5.2, .1, pine, -12 }, { .3, 0, .5, .1, 5.2, .1, pine, -12 },
    { 0, .8, .92, .6, .08, .1, pine }, { 0, 1.6, .76, .6, .08, .1, pine },
    { 0, 2.4, .58, .6, .08, .1, pine }, { 0, 3.2, .42, .6, .08, .1, pine },
    { 0, 4.0, .24, .6, .08, .1, pine } } }),
  -- What it says on the sign that she puts up for somebody honest: COD, PARTLY.
  at("NORDVÅG", 44.6, .9, 90, { id = "partly", hidden = true, boxes = with({
    { -.8, 0, -.06, .14, 1.2, .14, wood }, { .8, 0, -.06, .14, 1.2, .14, wood } },
    picture(0, 1, 2.2, plaster)) }),

  -- GRYTHOLMEN. The bowls of all those who have not come.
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
    picture(-.75, .5, 1.3, orange), picture(.75, .5, 1.3, orange)) }),

  -- SALTVIKA. The fish, who have never complained, and the coffee.
  at("SALTVIKA", 52, 1.75, 270, { id = "fish", boxes = {
    { 0, 0, 0, 1.7, .5, .7, blue }, { 0, .44, 0, 1.54, .1, .56, { 196, 226, 232 } },
    { -.5, .4, 0, .24, .56, .3, { 150, 172, 186 } }, { 0, .4, 0, .24, .68, .3, { 150, 172, 186 } },
    { .5, .4, 0, .24, .5, .3, { 150, 172, 186 } },
    { -.5, .74, .16, .1, .1, .04, black }, { 0, .86, .16, .1, .1, .04, black }, { .5, .68, .16, .1, .1, .04, black },
    { -.5, .56, .16, .14, .05, .04, gum }, { 0, .68, .16, .14, .05, .04, gum }, { .5, .5, .16, .14, .05, .04, gum } } }),
  at("SALTVIKA", 54.2, .3, 90, { id = "coffee", boxes = {
    { 0, 0, 0, .8, .7, .7, pine }, { 0, .3, .01, .84, .08, .72, wood },
    { 0, .7, 0, .34, .5, .34, red }, { 0, 1.2, 0, .24, .08, .24, black }, { .24, .9, 0, .2, .08, .1, red } } }),

  -- HAVNHOLMEN. Rosa, who likes to stand and look forward, and her suitcase.
  at("HAVNHOLMEN", 42.9, .2, 180, { id = "rosa", hidden = true, boxes = {
    { 0, 1.0, -.2, 1.15, 1.1, 2.3, { 150, 78, 48 } }, { 0, 1.3, -.8, 1.2, .84, .7, white },
    { 0, 1.0, .5, 1.2, .5, .5, white }, { 0, .8, -.7, .6, .24, .6, { 240, 170, 160 } },
    { -.4, 0, .65, .28, 1.1, .28, { 150, 78, 48 } }, { .4, 0, .65, .28, 1.1, .28, { 150, 78, 48 } },
    { -.4, 0, -1.1, .28, 1.1, .28, white }, { .4, 0, -1.1, .28, 1.1, .28, white },
    { 0, 1.7, 1.1, .5, .7, .5, { 150, 78, 48 } }, { 0, 1.8, 1.5, .66, .8, .7, { 150, 78, 48 } }, -- Neck and head,
    { 0, 1.75, 1.9, .56, .44, .3, { 240, 170, 160 } }, { 0, 2.2, 1.86, .2, .4, .04, white },
    { -.24, 2.25, 1.86, .12, .14, .06, black }, { .24, 2.25, 1.86, .12, .14, .06, black },
    { -.5, 2.3, 1.4, .36, .16, .2, { 150, 78, 48 } }, { .5, 2.3, 1.4, .36, .16, .2, { 150, 78, 48 } },
    { 0, 2.6, 1.45, 1.1, .08, 1, yellow }, { 0, 2.66, 1.45, .6, .26, .56, yellow }, { 0, 2.66, 1.45, .64, .1, .6, red }, -- a hat,
    { 0, 1.3, 1.45, .26, .3, .2, brass }, { 0, .9, -1.4, .1, 1.1, .1, { 150, 78, 48 } }, { 0, .7, -1.4, .2, .3, .2, white },
    { 1.3, 0, .5, .4, .62, .9, { 150, 60, 50 } }, { 1.3, .62, .5, .1, .12, .3, black } } }), -- and luggage.

  -- KIRKEVIK. The vicar's boat, on trestles, and what is under her since the tar came. The piano is
  -- on the shore below the church, where the moss is.
  at("KIRKEVIK", 38.2, -.4, 0, { id = "vicar's boat", boxes = {
    { 0, 0, -1.2, 1.3, .7, .16, wood }, { 0, 0, 1.2, 1.3, .7, .16, wood },
    { 0, .7, 0, .16, .14, 4, wood }, { 0, .84, 0, .8, .22, 3.6, pine }, { 0, 1.06, .06, 1.2, .22, 3.9, pine },
    { 0, 1.28, .1, 1.5, .26, 4.1, white }, { 0, 1.28, 2.3, .9, .3, .5, white }, { 0, 1.28, 2.6, .3, .5, .3, white },
    { 0, 1.54, .1, 1.56, .08, 4.1, { 120, 146, 96 } }, { 0, 1.55, .1, 1.2, .09, 3.7, { 92, 64, 44 } },
    { 0, 1.6, -.5, 1.4, .08, .3, pine }, { 0, 1.6, .8, 1.3, .08, .3, pine } } }),
  at("KIRKEVIK", 38.2, -.4, 0, { id = "tarred", hidden = true, boxes = {
    { 0, .68, 0, .24, .18, 4.04, black }, { 0, .82, 0, .88, .26, 3.68, black }, { 0, 1.05, .06, 1.28, .25, 3.98, black },
    { .67, .84, -.9, .05, .3, .12, black }, { .67, .7, .3, .05, .44, .1, black }, { .67, .9, 1.3, .05, .3, .14, black },
    { .3, .0, -.3, 1.2, .03, 1.5, black }, { .7, 0, .8, .6, .03, .5, black },
    { 1.2, 0, 1.7, .62, .8, .62, black }, { 1.2, .16, 1.7, .67, .09, .67, yellow }, -- One of Skjærvik's barrels.
    { 1.2, .7, 1.7, .08, .7, .08, pine, 20 } } }),
  { id = "piano", place = "KIRKEVIK", x = 3041, y = 1.1, z = 710, heading = 245, hidden = true, boxes = {
    { .3, -.9, .3, 3.8, 1.02, 2.6, pine }, -- Planks: the moss is soft.
    { 0, .12, 0, 2.3, 1.7, .7, { 96, 52, 36 } }, { 0, 1.82, 0, 2.44, .12, .82, { 120, 68, 46 } },
    { 0, .9, .5, 2.2, .16, .5, { 120, 68, 46 } }, { 0, 1.06, .52, 2.0, .06, .36, white },
    { -.66, 1.1, .46, .34, .06, .2, black }, { -.1, 1.1, .46, .34, .06, .2, black }, { .5, 1.1, .46, .34, .06, .2, black },
    { -1.0, .12, .62, .16, .8, .16, { 96, 52, 36 } }, { 1.0, .12, .62, .16, .8, .16, { 96, 52, 36 } },
    { 0, 1.26, .38, .8, .5, .06, cream }, { -.7, 1.94, 0, .8, .1, .6, { 112, 156, 70 } }, -- Hymns, and the first moss.
    { 1.5, .12, 1.1, .7, .5, .5, { 96, 52, 36 } }, { 1.5, .62, 1.1, .76, .1, .56, red },
    { .8, 1.94, 0, .24, .34, .5, white }, { .8, 2.2, .28, .2, .24, .22, white }, { .8, 2.26, .46, .08, .08, .16, orange },
    { .8, 2.08, -.2, .3, .12, .5, grey } } }, -- One of the four.

  -- GJESTEHAVN. The sign, the guest book, and the cod: whole, or its front at one end of the jetty
  -- and its back at the other, with something to read in between.
  at("GJESTEHAVN", 9.0, .6, 90, { id = "no mooring", boxes = {
    { 0, 0, 0, .16, 1.5, .16, wood }, { 0, 1.3, .1, 1.9, 1.1, .08, white }, { 0, 1.3, .15, 1.9, .1, .04, red },
    { 0, 2.3, .15, 1.9, .1, .04, red }, { -.9, 1.3, .15, .1, 1.1, .04, red }, { .9, 1.3, .15, .1, 1.1, .04, red },
    { -.42, 1.9, .15, .1, .3, .04, black }, { -.18, 1.9, .15, .1, .3, .04, black }, { -.3, 1.9, .15, .1, .3, .04, black, 0 },
    { .2, 1.9, .15, .32, .3, .04, black }, { .2, 1.98, .16, .14, .14, .05, white },
    { -.56, 1.52, .15, .3, .24, .04, black }, { -.14, 1.52, .15, .3, .24, .04, black }, { .26, 1.52, .15, .24, .24, .04, black },
    { .6, 1.52, .15, .24, .24, .04, black } } }),
  at("GJESTEHAVN", 12.0, 1.4, 90, { id = "guest book", boxes = {
    { 0, 0, 0, .2, .9, .2, wood }, { 0, .9, 0, .9, .1, .7, wood }, { 0, 1.0, .02, .74, .08, .5, { 62, 116, 168 } },
    { -.18, 1.08, .02, .33, .03, .44, white }, { .18, 1.08, .02, .33, .03, .44, white } } }),
  -- After the party the book is full, and there is a second one; and a chair with a small blue boat on it.
  at("GJESTEHAVN", 12.0, 1.4, 90, { id = "names", hidden = true, boxes = {
    { -.2, 1.11, .16, .24, .01, .03, black }, { -.17, 1.11, .08, .28, .01, .03, navy }, { -.2, 1.11, 0, .22, .01, .03, red }, { -.18, 1.11, -.08, .26, .01, .03, black },
    { .17, 1.11, .16, .26, .01, .03, navy }, { .19, 1.11, .08, .22, .01, .03, black }, { .17, 1.11, 0, .28, .01, .03, black }, { .19, 1.11, -.08, .24, .01, .03, navy } } }),
  at("GJESTEHAVN", 14.7, 1.4, 90, { id = "second book", hidden = true, boxes = {
    { 0, 0, 0, .2, .9, .2, pine }, { 0, .9, 0, .9, .1, .7, pine }, { 0, 1.0, .02, .74, .08, .5, red },
    { -.18, 1.08, .02, .33, .03, .44, white }, { .18, 1.08, .02, .33, .03, .44, white },
    { -.2, 1.11, .16, .24, .01, .03, black }, { -.17, 1.11, .08, .28, .01, .03, red }, { -.19, 1.11, 0, .24, .01, .03, navy }, { .3, 1.06, .2, .04, .3, .04, yellow, 20 } } }),
  at("GJESTEHAVN", 16.6, .5, 90, { id = "your chair", hidden = true, boxes = with(chair(1.7, white, blue), {
    { 0, 1.32, -.34, .56, .12, .04, blue }, { .02, 1.22, -.34, .4, .12, .04, blue }, { -.08, 1.44, -.34, .2, .16, .04, blue }, -- They were in a hurry.
    { -.06, 1.5, -.31, .08, .06, .03, yellow }, { .2, 1.44, -.34, .03, .34, .04, black }, { .28, 1.68, -.34, .16, .1, .04, red },
    { -.26, 1.12, -.34, .22, .05, .04, navy }, { .04, 1.09, -.34, .22, .05, .04, navy }, { .32, 1.12, -.34, .18, .05, .04, navy } }) }),
  -- The front page of 1974, on a fish box, until somebody takes it round: a table made of doors.
  at("GJESTEHAVN", 16.2, .9, 90, { id = "newspaper", hidden = true, boxes = {
    { 0, 0, 0, 1.5, .6, .8, pine }, { 0, .24, .01, 1.54, .08, .8, wood },
    { 0, .6, .1, 1.5, 1.9, .06, paper, -8 }, { 0, 2.2, .02, 1.26, .16, .06, black, -8 },
    { 0, 1.2, .09, 1.26, .86, .06, grey, -8 }, { 0, 1.32, .13, 1.1, .12, .06, wood, -8 },
    { -.42, 1.46, .11, .17, .2, .06, cream, -8 }, { -.14, 1.46, .11, .17, .26, .06, cream, -8 },
    { .14, 1.46, .11, .17, .2, .06, cream, -8 }, { .42, 1.46, .11, .17, .24, .06, cream, -8 },
    { 0, 1.02, .14, 1.26, .06, .06, iron, -8 }, { 0, .86, .16, 1.26, .06, .06, iron, -8 } } }),
  at("GJESTEHAVN", 23, 0, 0, { id = "the cod", hidden = true, boxes = with(with(fish(true, true), patch()), {
    { 0, -.1, -1.9, .4, 5.4, .4, wood }, { 0, -.1, 1.9, .4, 5.4, .4, wood },
    { 1.06, 5.5, .8, .04, .5, .36, paper, 25 }, { 1.09, 5.66, .82, .02, .08, .26, black, 25 } }) }), -- A corner of newspaper.
  at("GJESTEHAVN", 20, 0, 0, { id = "the front of the cod", hidden = true, boxes = with(fish(true, false), {
    { 0, -.1, -1.9, .4, 5.4, .4, wood }, { 0, -.1, -.4, .4, 4.9, .4, wood },
    { 0, 4.9, .6, 1.6, 2.5, .3, plaster }, { -.3, 5.4, 1.2, .6, 1.1, 1.4, paper, 12 }, { .3, 6.5, 1.1, .7, .8, 1.1, paper, -18 },
    { .2, 4.5, .9, .7, 1, .06, paper, 10 }, { .2, 4.8, .94, .5, .12, .06, black, 10 }, { .2, 5.1, .97, .5, .2, .06, grey, 10 } }) }),
  at("GJESTEHAVN", 42, 0, 0, { id = "the back of the cod", hidden = true, boxes = with(fish(false, true), {
    { 0, -.1, 1.2, .4, 5.4, .4, wood }, { 0, -.1, 2.6, .4, 5.9, .4, wood },
    { 0, 5.2, .4, 1.2, 1.8, .3, plaster }, { .1, 5.3, -.1, .7, .9, 1.2, paper, -14 }, { -.2, 6.1, .1, .6, .6, .6, paper, 25 } }) }),

  -- FISKEVÆR. Her scales are honest. The herring is one of several.
  at("FISKEVÆR", 7.6, .5, 90, { id = "scales", boxes = {
    { 0, 0, 0, 1.5, .8, .8, wood }, { 0, .8, 0, .6, .12, .5, iron }, { 0, .9, 0, .14, 1.3, .14, brass },
    { 0, 2.1, 0, 1.7, .1, .1, brass }, { 0, 2.2, 0, .2, .2, .16, brass },
    { -.78, 1.5, 0, .04, .6, .04, iron }, { .78, 1.4, 0, .04, .7, .04, iron },
    { -.78, 1.44, 0, .66, .08, .6, brass }, { .78, 1.34, 0, .66, .08, .6, brass },
    { -.78, 1.52, 0, .26, .26, .26, iron }, { .74, 1.42, 0, .6, .16, .2, { 150, 172, 186 } },
    { 1.06, 1.38, 0, .12, .26, .2, { 110, 134, 150 } } } }),
  at("FISKEVÆR", 9.6, -.2, 90, { id = "herring", boxes = {
    { 0, 0, 0, 1.3, .5, .9, { 100, 146, 176 } }, { 0, .4, 0, 1.14, .2, .74, { 186, 204, 212 } },
    { -.3, .56, .1, .5, .12, .16, { 126, 150, 168 } }, { .24, .56, -.14, .5, .12, .16, { 126, 150, 168 } },
    { 1.5, 0, .1, .9, .9, .9, { 150, 106, 66 } }, { 1.5, .2, .1, .96, .1, .96, iron }, { 1.5, .62, .1, .96, .1, .96, iron } } }),
  -- The one from 1996 has a jar of its own, on a box. And then the jar is empty, and it is open.
  at("FISKEVÆR", 3.0, .7, 90, { id = "jar", hidden = true, boxes = {
    { 0, 0, 0, 1, .7, .8, pine }, { 0, .7, 0, .62, .9, .62, { 156, 200, 190 } }, { 0, 1.6, 0, .66, .14, .66, red },
    { 0, .86, .3, .16, .6, .06, { 110, 134, 150 } }, { 0, 1.3, .32, .07, .07, .06, black } } }),
  at("FISKEVÆR", 3.0, .7, 90, { id = "opened", hidden = true, boxes = {
    { 0, 0, 0, 2.2, .7, .9, pine }, { -.72, .7, 0, .62, .9, .62, { 206, 226, 222 } }, { -.72, .7, 0, .64, .14, .64, { 156, 200, 190 } },
    { -.2, .7, .3, .44, .1, .44, red }, { .5, .7, -.1, 1.24, .74, .08, wood },
    { .46, .82, -.03, .9, .2, .08, { 126, 150, 168 } }, { .46, 1.12, -.03, .9, .2, .08, { 126, 150, 168 } }, -- In two halves.
    { .46, 1.0, -.02, .8, .14, .08, gum }, { .98, .8, -.02, .14, .56, .08, { 110, 134, 150 } }, { .14, 1.22, .03, .07, .07, .06, black } } }),

  -- SILDVIK. What he has caught, and a tin of what he uses. It is thin and white, with a stamp on it.
  at("SILDVIK", 2.6, 1.5, 180, { id = "bait", boxes = {
    { 0, 0, 0, .8, .8, .8, grey }, { 0, .7, 0, .7, .16, .7, { 186, 204, 212 } },
    { -.12, .7, .1, .14, .5, .2, { 126, 150, 168 }, 12 }, { .16, .7, -.1, .14, .56, .2, { 126, 150, 168 }, -14 },
    { .95, 0, .1, .7, .36, .5, { 200, 60, 52 } }, { .82, .24, .1, .36, .3, .04, white, 12 }, { 1.08, .22, .0, .34, .34, .04, cream, -10 },
    { .92, .44, .15, .09, .09, .03, red, 12 } } }),
  at("SILDVIK", 2.6, 1.3, 180, { id = "the rod", hidden = true, boxes = { -- Put down, across the box.
    { 0, .86, 1.7, .14, .14, 5.4, pine }, { 0, .84, -.6, .2, .2, .7, iron }, { .14, .8, -.2, .2, .2, .2, iron },
    { 0, -.1, 4.36, .05, .96, .05, white }, { 0, -.3, 4.36, .24, .26, .24, red } } })
}

-- When the hidden ones are out, people and things, of the state S. They are put away again when they no longer are.
local function on_tour(s) return s.done.exhibition or s.job and s.job.id == "exhibition" end
local function broken(s) return s.broke and s.broke.exhibition end
local when = {
  newspaper = function(s) return s.done.exhibition and not s.tale end,
  jar = function(s) return s.done.herring and not s.done.letter end,
  opened = function(s) return s.done.letter and not s.done.margin end,
  ingrid = function(s) return not s.done.laugh end,
  ["ingrid seated"] = function(s) return s.done.laugh end,
  halvard = function(s) return not (s.tale and s.tale.up) end,
  ["halvard upright"] = function(s) return s.tale and s.tale.up end,
  agda = function(s) return not (s.tale and s.tale.asleep) end,
  ["agda asleep"] = function(s) return s.tale and s.tale.asleep end,
  ["man with a rod"] = function(s) return not s.done.postman end,
  postman = function(s) return s.done.postman end,
  ["the rod"] = function(s) return s.done.postman end,
  patch = function(s) return not on_tour(s) end,
  ladder = function(s) return not on_tour(s) end,
  hooks = on_tour,
  ["the cod"] = function(s) return s.done.exhibition and not broken(s) end,
  ["the front of the cod"] = function(s) return s.done.exhibition and broken(s) end,
  ["the back of the cod"] = function(s) return s.done.exhibition and broken(s) end,
  piano = function(s) return s.done.piano end,
  rosa = function(s) return s.done.cow end,
  tarred = function(s) return s.done.tar end,
  partly = function(s) return s.told and s.told.cod == "truth" end,
  photographs = function(s) return s.told and s.told.cod == "lie" end,
  ["his bowl"] = function(s) return s.done.soup end,
  ["your bowl"] = function(s) return (s.regard.GRYTHOLMEN or 0) >= 3 end,
  bell = function(s) return s.done.bell end
}
for _, id in ipairs({ "names", "second book", "your chair" }) do
  when[id] = function(s) return party.phase(s) == "over" or party.since(s, "morning") end
end

with(things, chairs.things)
for id, due in pairs(chairs.when) do when[id] = due end

-- And the second party. Whoever has gone there is not at home, and nor is what they have taken along.
local one, taken = {}, {}
for _, p in ipairs(people) do one[p.id] = p end
for _, t in ipairs(things) do taken[t.id] = t end
local evening = guests(one, fish, patch, taken.rosa.boxes, taken.piano.boxes)
local function gone(id, place, after)
  local due = when[id] or function() return true end
  local thing = one[id] or taken[id]
  thing.hidden = true
  when[id] = function(s)
    local away
    if after then away = party.since(s, after) and not party.since(s, "morning") else away = party.fetched(s, place) end
    return not away and due(s)
  end
end
for _, p in ipairs(people) do
  if p.place == "SKJÆRVIK" then gone(p.id, p.place, "serve")
  elseif p.place == "SILDVIK" then gone(p.id, p.place, "music")
  elseif p.id ~= "harbour master" and p.id ~= "his wife" then gone(p.id, p.place) end
end
for _, t in ipairs(chairs.things) do
  if t.id:sub(1, 6) == "chair " then gone(t.id, t.place) end
end
gone("bell", "GRYTHOLMEN")
gone("piano", "KIRKEVIK")
gone("rosa", "HAVNHOLMEN")
gone("blessed", "KIRKEVIK")
gone("the cod", nil, "come")
gone("the front of the cod", nil, "come")
gone("the back of the cod", nil, "come")
one["his wife"].hidden = true
when["his wife"] = function(s)
  local phase = party.phase(s)
  return phase ~= "out" and (phase ~= "table" or party.since(s, "morning"))
end

-- And ever after, as soon as the player has been somewhere else: Agda has her hands free, his wife has
-- hung up her coat, and the postman has something to deliver.
local function settled(s) return party.phase(s) == "over" and s.after and s.after.away end
local function instead(id, changes)
  local due = when[id]
  when[id] = function(s) return not settled(s) and due(s) end
  local other = like(one[id], changes)
  other.hidden = true
  people[#people + 1], when[other.id] = other, settled
end
instead("agda", { id = "agda in daylight", manner = "waits", hand = {} })
instead("postman", { id = "postman with post", manner = "waits", hand = {
  { 0, -.1, .1, .34, .24, .04, white, 12 }, { .06, -.02, .13, .34, .24, .04, cream, -8 }, { .16, .12, .16, .08, .08, .03, red, -8 } } })
instead("his wife", { id = "his wife at home", coat = { 74, 134, 150 }, hand = {}, manner = "waits", body = {
  { 0, .14, 0, .58, .7, .42, { 74, 134, 150 } }, { 0, .3, .21, .4, .62, .04, cream }, { 0, .86, 0, .6, .08, .4, cream },
  { 0, 1.24, .02, .4, .08, .34, white } } })
-- On the opening trip only. Aboard figures disappear with their boats.
people[#people + 1] = { id = "liv", name = "LIV", aboard = "lark", hidden = true, manner = "waits",
  x = 0, y = .2, z = -.8, heading = 0, size = 1.3, coat = red, trousers = navy,
  head = face({ 212, 146, 115 }, { { 0, .27, 0, .43, .22, .43, cream }, { 0, .49, 0, .14, .12, .14, red },
    { 0, .05, -.17, .42, .24, .12, wood } }),
  body = { { 0, 1.2, 0, .57, .15, .37, white } }, hand = { { 0, -.06, 0, .19, .22, .18, cream } } }
people[#people + 1] = { id = "odd", name = "ODD", aboard = "sprat", hidden = true, manner = "fishes",
  x = .5, y = .19, z = .4, heading = 90, size = 1.25, coat = yellow, trousers = navy,
  head = face({ 212, 146, 115 }, { { 0, .27, 0, .44, .17, .44, navy }, { 0, .26, .24, .39, .06, .16, navy },
    { 0, -.09, .09, .34, .17, .21, grey } }),
  hand = { { 0, -.43, 0, .08, .55, .08, iron }, { 0, -.17, 0, .24, .18, .24, orange } } }
when.liv = function(s) return s.out.lark and s.liv ~= "in" end
when.odd = function(s) return s.out.sprat end
with(people, evening.people)
with(things, evening.things)
for id, due in pairs(evening.when) do when[id] = due end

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

local afloat = {}
local everyday = require("everyday")
for _, list in ipairs({ require("boats").cast, require("boats").trade, everyday.boats }) do
  for _, boat in ipairs(list) do afloat[#afloat + 1] = boat end
end
for _, who in ipairs(require("boats").crew) do people[#people + 1] = who end
with(people, everyday.people)
with(things, everyday.things)
return { cast = { people = people, things = things, flags = flags, boats = afloat }, when = when,
  sails = evening.sails }
