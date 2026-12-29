-- What comes out on the quays while the letters go round: in each village the good chair that nobody
-- likes to sit in, because it belongs to somebody else, and what the confessions leave behind.
-- Whose chair it is can be seen: they all went home with the wrong one in 1974.
-- After the second party they have all taken the wrong one home again.
local boxes, party = require("boxes"), require("party")
local c, at, chair, with = boxes.colours, boxes.at, boxes.chair, boxes.with
local black, iron, grey, white, cream, yellow = c.black, c.iron, c.grey, c.white, c.cream, c.yellow
local wood, pine, red, brass, blue, feather = c.wood, c.pine, c.red, c.brass, c.blue, c.feather
local rose, mint, green, wine = { 240, 140, 160 }, { 150, 214, 180 }, { 66, 128, 84 }, { 160, 34, 44 }

-- A gull that stands at X, Z and looks HIGH up or not.
local function gull(x, z, high)
  return { { x - .07, 0, z, .05, .2, .05, c.orange }, { x + .07, 0, z, .05, .2, .05, c.orange },
    { x, .2, z, .32, .34, .62, white }, { x, .3, z - .16, .36, .16, .5, feather },
    { x, .46 + high, z + .28, .24, .3, .26, white }, { x, .56 + high, z + .48, .08, .08, .18, c.orange },
    { x, .64 + high, z + .36, .26, .06, .06, black } }
end

local things = {
  -- The vicar's, in Saltvika: white and very upright, with a cross on its back.
  at("SALTVIKA", 48.4, .4, 90, { id = "chair SALTVIKA", hidden = true, boxes = with(chair(1.7, white, wine), {
    { 0, 2.0, -.43, .8, .5, .14, white }, { 0, 2.5, -.43, .44, .3, .14, white }, { 0, 2.8, -.43, .16, .22, .14, brass },
    { 0, 1.1, -.33, .14, 1.2, .06, brass }, { 0, 1.75, -.33, .5, .14, .06, brass } }) }),
  -- Big Ingrid's, in Havnholmen: there is room for all of her.
  at("HAVNHOLMEN", 36.9, .3, 90, { id = "chair HAVNHOLMEN", hidden = true, boxes = {
    { 0, .26, 0, 2, .56, 1.5, red }, { 0, .26, -.7, 2, 2.1, .42, red }, { 0, 2.3, -.7, 1.4, .24, .4, red },
    { -1.06, .26, .04, .42, 1.1, 1.6, wine }, { 1.06, .26, .04, .42, 1.1, 1.6, wine },
    { 0, .82, .08, 1.6, .24, 1.3, cream }, { 0, 1.8, -.46, 1.0, .6, .05, white }, -- Somebody crocheted that.
    { -.9, 0, .6, .2, .28, .2, wood }, { .9, 0, .6, .2, .28, .2, wood }, { -.9, 0, -.6, .2, .28, .2, wood }, { .9, 0, -.6, .2, .28, .2, wood } } }),
  -- Old Halvard's, in Kirkevik: it has been tarred, every spring, until 1974.
  at("KIRKEVIK", 30.4, .4, 90, { id = "chair KIRKEVIK", hidden = true, boxes = with(chair(1.7, black, iron), {
    { -.42, .9, -.42, .2, 1.4, .2, black }, { .42, .9, -.42, .2, 1.4, .2, black }, { 0, 2.0, -.42, 1.04, .3, .16, black },
    { 0, 1.3, -.34, .98, .16, .05, yellow }, { 0, 1.7, -.34, .98, .16, .05, yellow },
    { -.5, .7, .06, .16, .5, .9, black }, { .5, .7, .06, .16, .5, .9, black } }) }),
  -- The cook's, in Nordvåg: from a small kitchen, with a heart in its back.
  at("NORDVÅG", 46.8, .4, 90, { id = "chair NORDVÅG", hidden = true, boxes = with(chair(1.35, rose, mint), {
    { 0, 1.6, -.34, .6, .5, .11, rose }, { -.44, 1.5, -.34, .16, .8, .14, white }, { .44, 1.5, -.34, .16, .8, .14, white },
    { -.11, 1.56, -.27, .2, .2, .05, wine }, { .11, 1.56, -.27, .2, .2, .05, wine }, { 0, 1.42, -.27, .24, .2, .05, wine },
    { 0, 1.3, -.27, .1, .14, .05, wine } }) }),
  -- Agda's, in Grytholmen: lighthouse blue, with a lamp on top. The cook has kept it under a cloth.
  at("GRYTHOLMEN", 44.2, .3, 90, { id = "cloth", hidden = true, boxes = {
    { 0, 0, .02, 1.12, .9, 1.06, cream }, { 0, .9, -.4, 1.08, 1.3, .3, cream }, { 0, .88, 0, 1.06, .1, 1.0, white },
    { .2, .3, .56, .2, .16, .02, c.orange }, { -.3, .62, .56, .14, .12, .02, c.orange }, { 0, 0, .56, 1.12, .1, .04, red } } }),
  at("GRYTHOLMEN", 44.2, .3, 90, { id = "chair GRYTHOLMEN", hidden = true, boxes = with(chair(1.7, blue, red), {
    { 0, 2.06, -.42, 1.1, .16, .18, white }, { 0, .9, 0, .8, .14, .74, { 246, 150, 138 } },
    { 0, 2.22, -.42, .44, .1, .34, iron }, { 0, 2.32, -.42, .32, .36, .26, { 255, 232, 130 } }, { 0, 2.68, -.42, .44, .12, .34, iron },
    { 0, 1.3, -.34, .96, .14, .05, white }, { 0, 1.66, -.34, .96, .14, .05, white } }) }),
  -- Ragna's, in Skjærvik: marked off in centimetres up the back, and with a label.
  at("SKJÆRVIK", 38.4, .3, 90, { id = "chair SKJÆRVIK", hidden = true, boxes = with(chair(1.7, green, cream), {
    { 0, 2.0, -.43, .3, .9, .12, green }, { 0, 2.8, -.43, 1.3, .12, .14, brass }, { -.6, 2.44, -.43, .3, .06, .3, brass }, { .6, 2.44, -.43, .3, .06, .3, brass },
    { -.6, 2.5, -.43, .03, .3, .03, iron }, { .6, 2.5, -.43, .03, .3, .03, iron },
    { -.26, 1.1, -.33, .34, .06, .05, white }, { -.3, 1.3, -.33, .24, .06, .05, white }, { -.26, 1.5, -.33, .34, .06, .05, white },
    { -.3, 1.7, -.33, .24, .06, .05, white }, { -.26, 1.9, -.33, .34, .06, .05, white },
    { .3, .5, .5, .5, .34, .04, white, 8 }, { .3, .66, .53, .34, .05, .03, black, 8 } }) }),
  -- Tore's, in Fiskevær: yellow, with a fish on it that he has painted himself.
  at("FISKEVÆR", 12.8, .3, 90, { id = "chair FISKEVÆR", hidden = true, boxes = with(chair(1.7, yellow, blue), {
    { 0, 1.9, -.43, .7, .3, .13, yellow }, { -.04, 1.4, -.33, .56, .3, .06, blue }, { .32, 1.34, -.33, .14, .42, .06, blue },
    { -.2, 1.58, -.29, .07, .07, .04, white },
    { .5, 1.96, -.43, .6, .1, .6, c.orange }, { .5, 2.06, -.43, .4, .26, .4, c.orange } }) }), -- And his other hat.

  -- KIRKEVIK. A wheelbarrow and four gulls, all of them blessed.
  at("KIRKEVIK", 27.2, .6, 70, { id = "blessed", hidden = true, boxes = with(with(with(with({
    { 0, .5, 0, 1, .46, 1.3, green }, { 0, .9, 0, 1.1, .1, 1.4, wood }, { 0, 0, .95, .16, .6, .6, black }, { 0, .2, .95, .2, .2, .2, grey },
    { -.42, .6, -1.1, .1, .1, 1.3, pine }, { .42, .6, -1.1, .1, .1, 1.3, pine }, { -.42, 0, -.5, .1, .6, .1, iron }, { .42, 0, -.5, .1, .6, .1, iron },
    { 0, .92, .1, .7, .2, .8, { 92, 64, 44 } } }, gull(-1.3, .3, 0)), gull(1.2, .5, .1)), gull(1.9, -.4, 0)), gull(-1.9, -.7, .12)) }),

  -- HAVNHOLMEN. The lamp, turned off for the afternoon.
  at("HAVNHOLMEN", 38.8, .9, 90, { id = "dark lamp", hidden = true, boxes = {
    { 0, 0, 0, .5, .12, .5, iron }, { 0, .12, 0, .38, .5, .38, { 96, 110, 112 } }, { 0, .62, 0, .54, .12, .54, iron },
    { 0, .74, 0, .08, .16, .08, iron }, { -.23, .12, .23, .06, .5, .06, iron }, { .23, .12, .23, .06, .5, .06, iron } } }),

  -- FISKEVÆR. The book from 1974, open, with one line in the margin.
  at("FISKEVÆR", 3.0, .7, 90, { id = "margin", hidden = true, boxes = {
    { 0, 0, 0, 2.2, .7, .9, pine }, { 0, .66, 0, 1.9, 1.3, .1, { 120, 44, 40 }, -16 },
    { -.46, .74, .08, .86, 1.14, .08, cream, -16 }, { .46, .74, .08, .86, 1.14, .08, cream, -16 },
    { -.42, 1.62, .02, .56, .06, .05, iron, -16 }, { -.42, 1.42, .08, .56, .06, .05, iron, -16 }, { -.42, 1.22, .13, .56, .06, .05, iron, -16 },
    { .38, 1.62, .02, .5, .06, .05, iron, -16 }, { .38, 1.42, .08, .5, .06, .05, iron, -16 }, { .38, 1.02, .19, .5, .06, .05, iron, -16 },
    { .76, 1.18, .14, .16, .34, .05, red, -16 }, -- There.
    { -1.0, .7, .2, .16, .24, .16, blue } } }),

  -- SILDVIK. The box from under the bed, and somebody who has read what was in it.
  at("SILDVIK", 5.6, .9, 180, { id = "box", hidden = true, boxes = {
    { 0, 0, 0, 1.1, .1, .8, wood }, { 0, 0, .4, 1.1, .5, .08, wood }, { 0, 0, -.4, 1.1, .5, .08, wood },
    { -.52, 0, 0, .08, .5, .8, wood }, { .52, 0, 0, .08, .5, .8, wood }, { 0, .3, -.66, 1.1, .8, .08, pine, -20 },
    { .1, .1, .1, .3, .06, .2, white, 0 }, { -.24, .1, -.1, .2, .05, .2, cream },
    { .28, .5, .4, .16, .16, .24, grey }, { .28, .56, .56, .1, .1, .12, grey }, { .22, .64, .5, .07, .09, .03, rose }, { .34, .64, .5, .07, .09, .03, rose } } })
}

local when = {
  cloth = function(s) return not s.done["read GRYTHOLMEN"] end,
  blessed = function(s) return s.done.blessing end,
  ["dark lamp"] = function(s) return s.tale and s.tale.asleep end,
  margin = function(s) return s.done.margin end,
  box = function(s) return s.done.letters end
}

-- Whose stands WHERE afterwards: the chair that stood in the other village until the party.
local afterwards = { SALTVIKA = "GRYTHOLMEN", HAVNHOLMEN = "KIRKEVIK", KIRKEVIK = "FISKEVÆR", ["NORDVÅG"] = "SKJÆRVIK",
  GRYTHOLMEN = "SALTVIKA", ["SKJÆRVIK"] = "HAVNHOLMEN", ["FISKEVÆR"] = "NORDVÅG" }
local function over(s) return party.phase(s) == "over" or party.since(s, "morning") end
local good = {}
for _, thing in ipairs(things) do
  if thing.id:sub(1, 6) == "chair " then
    good[#good + 1], good[thing.place] = thing, thing
    local read = "read " .. thing.place
    when[thing.id] = function(s) return s.done[read] and not over(s) end
  end
end
for _, old in ipairs(good) do
  local other = boxes.like(old, { id = "wrong " .. old.place, boxes = good[afterwards[old.place]].boxes })
  if old.place == "NORDVÅG" then other.y = other.y - .2 end -- She sits lower than Ragna.
  things[#things + 1], when[other.id] = other, over
end

return { things = things, when = when }
