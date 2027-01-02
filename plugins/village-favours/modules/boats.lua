-- LENT is what a village lets a well-known sailor have, in the format of scene.work.boats.
-- They are for fun and not for realism: RESPONSE has them gather way and come round twice as soon as
-- hulls of their size, and with a third less of the usual quadratic drag they run.
-- HALV FEM is light and has far too much engine: 47 knots, half of them in a second, and off the
-- top of every swell.
-- PLAN B is heavy: 37 knots, and the slowest to gather them, but less in the air than HALV FEM in the
-- same sea, and rolling half as much. That is the long support_fore, which reaches over the waves, and the big
-- roll_inertia. Her wake is the highest there is: wake_scale decides from what speed people mind it,
-- about 5 m/s for her, 6 for HALV FEM and 7 for PLAN A.
-- PLAN A is long, low and loud, and makes 75 knots. She jumps wherever there is anything to jump off.
local response, drag = 2, .025 / 1.5
local lent = {
  { id = "plan_b", model = "workboat", length = 9.4, beam = 3.2, name = "PLAN B",
    hull = { 196, 58, 44 }, deck = { 206, 172, 118 },
    trim = { 250, 240, 214 },
    handling = { thrust = 6.225, response = response, drag_quadratic = drag, yaw_inertia = 6, support_fore = 4, support_across = .7,
      pitch_inertia = 5, roll_inertia = 6, engine_arm = 5, lateral_grip = .6,
      max_engine_angle = .435, wake_scale = 1.6, planing = { enter = 7.5, exit = 6 } } },
  { id = "fishing", model = "skiff", length = 5.5, beam = 2.1, name = "HALV FEM",
    hull = { 156, 80, 42 }, deck = { 206, 172, 118 }, trim = { 246, 232, 198 },
    handling = { thrust = 9.3, response = response, drag_quadratic = drag, support_fore = 1.6, support_across = .7,
      pitch_inertia = 2.6, roll_inertia = .7, engine_arm = 2.4, lateral_grip = .85,
      max_engine_angle = .348, planing = { enter = 5, exit = 4 } } },
  { id = "plan_a", model = "speedboat", length = 7.2, beam = 2, name = "PLAN A",
    hull = { 30, 44, 78 }, deck = { 206, 172, 118 }, trim = { 244, 122, 40 },
    handling = { thrust = 20.85, response = response, drag_quadratic = drag, yaw_inertia = 5, support_fore = 2.2, support_across = .65,
      pitch_inertia = 4, roll_inertia = .8, engine_arm = 3.3, lateral_grip = .8,
      max_engine_angle = .2436, wake_scale = .8, planing = { enter = 6, exit = 5 } } }
}

-- CAST are the villages' own, which are only looked at. modules/guests.lua says when they are where.
-- Berth 1 is at home, 2 is at the party, and 3 is where it was the morning after: they all went home
-- in the wrong one, except for Halvard, who rowed. His berth 1 and the postman's are out at sea, and
-- a route leads in from there. The moored boats of the world itself lie in between, so a new berth has
-- to be tried out: tests/session/validate_village_party.c does.
--
-- ROUTES are what the others sail for ever once they have been to the party: from the wrong home to
-- somebody else's quay, and back. They go in with the bow to the quay. The long parts are from the
-- game's own route planner (core/boat_route_search.h), and the ends are laid by hand;
-- tests/session/validate_village_party.c looks them over against the planner's chart, and sails them.
-- Skjaervik's black boat has gone home by then, and has an hour to keep: dinner.
local HOST = "GJESTEHAVN"
local function berth(place, x, z, heading) return { place = place, x = x, z = z, heading = heading } end
local home = {
  ingrid = berth("NORDVÅG", 3581.6, -2332.1, 105), grass = berth("NORDVÅG", 3561.1, -2342.1, 105),
  soup = berth("GRYTHOLMEN", 1287.6, 230.6, 30), other = berth("GRYTHOLMEN", 1290.6, 227.6, 150),
  black = berth("SKJÆRVIK", 3480.2, -502.1, 0), halvard = berth("SKJÆRVIK", 3479.7, -524.1, 0),
  tore = berth("SALTVIKA", -17.9, 61.4, 0), brother = berth("SALTVIKA", -18.4, 66.4, 255),
  agda = berth("HAVNHOLMEN", 2303.8, -506.0, 60), church = berth("KIRKEVIK", 3074.7, 800.0, 150),
  ragna = berth("FISKEVÆR", 2123.1, -300.2, 15), postman = berth("SILDVIK", 4425, 2793, 0)
}
local routes = {
  ["tore's boat"] = { rest = 90, points = { { 2303.8, -506 }, { 2313, -497 }, { 2316, -474 }, { 2340, -463 }, { 2392, -472 }, { 2584, -248 },
    { 2856, -104 }, { 3112, -600 }, { 3336, -600 }, { 3446, -540.3 }, { 3460.8, -540.3 } } },
  ["his brother's boat"] = { rest = 60, points = { { 3074.7, 800 }, { 3065.8, 806.7 }, { 3045, 815 }, { 3027, 845 }, { 3048, 1224 }, { 2968, 1704 },
    { 3048, 1944 }, { 3336, 2040 }, { 4040, 2840 }, { 4264, 2888 }, { 4340, 2870 }, { 4395, 2810 }, { 4402, 2783.3 }, { 4416, 2783.3 } } },
  ["agda's boat"] = { rest = 80, points = { { -17.9, 61.4 }, { -4, 58 }, { 30, 62 }, { 45, 48 }, { 40, 20 }, { -24, -312 }, { 40, -424 }, { 200, -472 },
    { 1848, 40 }, { 1944, -24 }, { 2360, -376 }, { 2392, -472 }, { 2362, -490 }, { 2343.2, -512.4 }, { 2331, -505.4 } } },
  ["the soup boat"] = { rest = 70, points = { { 3480.2, -502.1 }, { 3466, -506 }, { 3440, -530 }, { 3400, -584 }, { 3400, -1000 }, { 3896, -1656 },
    { 3735, -2190 }, { 3762, -2198 }, { 3777.2, -2195 }, { 3785.5, -2184.2 } } },
  ["the other soup boat"] = { rest = 100, points = { { -18.4, 66.4 }, { -2, 70 }, { 30, 66 }, { 47, 48 }, { 42, 20 }, { -20, -312 }, { 44, -420 },
    { 200, -466 }, { 1288, -40 }, { 1336, 40 }, { 1320, 220 }, { 1288.3, 265.9 }, { 1276.1, 258.9 } } },
  ["the church boat"] = { rest = 60, points = { { 1290.6, 227.6 }, { 1304, 222 }, { 1912, 8 }, { 2085, -266 }, { 2091.2, -291.9 }, { 2096.4, -304.9 } } },
  ["ingrid's boat"] = { rest = 80, points = { { 2123.1, -300.2 }, { 2114, -295 }, { 2105.5, -281 }, { 2106, -264 }, { 2360, -152 }, { 2856, -104 }, { 3400, -1128 },
    { 3896, -1656 }, { 3880, -1736 }, { 3600, -2280 }, { 3557.7, -2322.3 }, { 3565.5, -2336.3 } } },
  ["the grass boat"] = { speed = 6, rest = 60, points = { { 1287.6, 230.6 }, { 1301, 238 }, { 1330, 210 }, { 2168, 8 }, { 2440, -24 }, { 2744, 56 }, { 3240, 488 },
    { 3768, 1064 }, { 4696, 2456 }, { 4536, 2648 }, { 4360, 2664 }, { 4280, 2872 }, { 4008, 2824 }, { 3256, 1960 }, { 3064, 1960 },
    { 2968, 1736 }, { 3016, 1304 }, { 3048, 1224 }, { 3024, 850 }, { 3040, 815 }, { 3053.5, 811 }, { 3059.5, 823.7 } } },
  ["ragna's boat"] = { speed = 3, rest = 120, points = { { 3581.6, -2332.1 }, { 3577, -2318 }, { 3600, -2290 }, { 3735, -2205 }, { 3767.6, -2192.9 }, { 3775.9, -2179.3 } } },
  ["the black boat"] = { speed = 5, rest = 110, hour = 17.5, points = { { 3477.9, -548.8 }, { 3463.9, -548.8 }, { 3336, -584 }, { 3144, -616 }, { 2904, -344 }, { 2888, -136 }, { 2776, -104 },
    { 1330, 170 }, { 1310, 240 }, { 1283.2, 275.3 }, { 1271, 268.3 } } }
}
local function boat(id, mine, x, z, heading, wrong, look)
  look.id, look.hidden = id, true
  look.berths = { home[mine], berth(HOST, x, z, heading), home[wrong] }
  look.route = routes[id]
  -- Round the end of the longest jetty, for whoever comes from the south: the farther along it a berth is,
  -- the wider, so that nobody crosses the way of another.
  look.berths[2].by = z > -2192 and { 3740, -2176 } or z > -2208 and { 3734, -2175 } or { 3728, -2174 }
  return look
end
local function caller(id, mine, x, z, heading, points, look)
  look.id, look.hidden = id, true
  look.berths = { berth(HOST, points[1][1], points[1][2], heading), berth(HOST, x, z, heading), home[mine] }
  look.route = { points = points, speed = 3, rest = 30 }
  return look
end
local white, black, pine, iron = { 250, 248, 238 }, { 40, 38, 44 }, { 206, 172, 118 }, { 58, 60, 68 }
local lamplight = { 255, 224, 130 }
-- A lantern on a pole at the stern.
local function lantern(z)
  return { { 0, .5, z, .08, 1.5, .08, iron }, { 0, 2, z, .26, .34, .26, lamplight, 0, "glows" }, { 0, 2.34, z, .32, .08, .32, iron } }
end

-- TRADE are those who have work to do and take no part in anything: they sail from the first day,
-- each between two villages, and lie to for a while off either. The routes are the planner's, moved a
-- few metres to the side of each other; tests/session/validate_village_party.c looks them over. None comes
-- into the sound between Saltvika and Båtvik, where the opening trip has its own meetings.
local cargoes = {
  milk = { { -.5, .35, .7, .4, .7, .4, iron }, { .1, .35, .8, .4, .7, .4, iron }, { .5, .35, .3, .4, .7, .4, iron } },
  coal = { { 0, .3, .7, 1.3, .5, 1.6, { 34, 34, 38 } }, { .1, .8, .7, .7, .25, .9, { 34, 34, 38 } } },
  fish = { { -.35, .35, .7, .6, .35, .9, pine }, { .4, .35, .6, .6, .35, .9, pine }, { -.35, .7, .7, .5, .08, .8, { 170, 190, 204 } } },
  planks = { { -.2, .4, .7, .7, .3, 2.6, pine }, { .35, .4, .6, .3, .5, 2.2, { 222, 192, 140 } } },
  pots = { { -.3, .35, .9, .6, .5, .6, { 130, 94, 62 } }, { .35, .35, .8, .6, .5, .6, { 130, 94, 62 } }, { 0, .85, .85, .6, .5, .6, { 160, 120, 76 } } }
}
-- CREW steers them, each in a coat and a cap at the stern: people, so that they wave and shake a fist.
local crew = {}
local function trade(id, place, speed, rest, points, look, coat, cargo)
  look.id, look.hidden = id, true
  look.berths = { berth(place, points[1][1], points[1][2], 0) }
  look.route = { points = points, speed = speed, rest = rest }
  look.boxes = {}
  crew[#crew + 1] = { id = id:sub(5) .. " crew", name = id:upper(), aboard = id, manner = "waits", x = 0, y = .4,
    z = -look.length * .3, heading = 0, size = 1.05, coat = coat, trousers = { 48, 56, 78 }, skin = { 226, 176, 146 },
    head = { { -.1, .16, .15, .06, .07, .03, black }, { .1, .16, .15, .06, .07, .03, black },
      { 0, .32, 0, .42, .14, .42, { 40, 38, 44 } }, { 0, .3, .2, .32, .05, .16, { 40, 38, 44 } },
      { -.05, .02, .16, .1, .05, .05, { 122, 96, 74 } }, { .05, .02, .16, .1, .05, .05, { 122, 96, 74 } } },
    body = { { 0, .98, 0, .42, .12, .38, { 206, 52, 60 } } } }
  for _, box in ipairs(cargo and cargoes[cargo] or {}) do look.boxes[#look.boxes + 1] = box end
  for _, box in ipairs(lantern(-look.length * .42)) do look.boxes[#look.boxes + 1] = box end
  return look
end
local traders = {
  trade("the milk boat", "SALTVIKA", 5, 40, { { 1, -104 }, { -15, -328 }, { 49, -440 }, { 209, -472 }, { 1297, -40 },
    { 1345, 40 }, { 1329, 168 } },
    { model = "workboat", length = 7.2, hull = { 236, 232, 214 }, deck = pine, trim = white }, { 62, 116, 168 }, "milk"),
  trade("the coal boat", "GRYTHOLMEN", 4, 50, { { 1329, 190 }, { 1313, -370 }, { 1153, -546 }, { 1153, -658 },
    { 1265, -770 }, { 1969, -770 }, { 2161, -674 } },
    { model = "workboat", length = 7.8, hull = { 58, 60, 68 }, deck = pine, trim = white }, { 150, 48, 40 }, "coal"),
  trade("the herring boat", "HAVNHOLMEN", 6, 60, { { 2208, -635 }, { 1920, -795 }, { 1264, -779 }, { 1168, -635 },
    { 1168, -539 }, { 1696, 5 }, { 1904, 37 }, { 2896, -123 }, { 3120, -603 }, { 3216, -619 }, { 3376, -571 } },
    { model = "workboat", length = 7.6, hull = { 66, 128, 84 }, deck = pine, trim = white }, { 255, 203, 40 }, "fish"),
  trade("the night fisher", "KIRKEVIK", 5, 70, { { 2989, 783 }, { 3069, 1151 }, { 2973, 1679 }, { 3021, 1919 },
    { 3181, 2015 }, { 3341, 2031 }, { 4045, 2847 }, { 4269, 2895 }, { 4349, 2783 } },
    { model = "skiff", length = 5.6, hull = { 62, 116, 168 }, deck = pine, trim = white }, { 255, 203, 40 }, "fish"),
  trade("the plank boat", "SKJÆRVIK", 5, 50, { { 3391, -570 }, { 3391, -1130 }, { 3903, -1658 }, { 3839, -1786 },
    { 3519, -2250 } },
    { model = "workboat", length = 7.4, hull = { 150, 48, 40 }, deck = pine, trim = white }, { 40, 38, 44 }, "planks"),
  trade("the guest boat", "GJESTEHAVN", 7, 40, { { 3712, -2093 }, { 3920, -1661 }, { 3872, -317 }, { 3472, -45 },
    { 3440, 67 }, { 3456, 275 }, { 4288, 2003 }, { 4704, 2435 }, { 4640, 2563 }, { 4528, 2643 } },
    { model = "cruiser", length = 7.6, hull = { 250, 248, 238 }, deck = pine, trim = white }, { 206, 52, 60 }, nil),
  trade("the hurried boat", "SALTVIKA", 8, 30, { { -17, -118 }, { -33, -326 }, { 31, -438 }, { 191, -470 },
    { 1839, 42 }, { 1951, -22 }, { 2159, -230 } },
    { model = "runabout", length = 5.8, hull = { 206, 52, 60 }, deck = pine, trim = white }, { 250, 248, 238 }, nil),
  trade("the pot boat", "FISKEVÆR", 4.5, 60, { { 2324, -224 }, { 2852, -112 }, { 3108, -608 }, { 3204, -624 },
    { 3268, -608 } },
    { model = "skiff", length = 5.4, hull = { 240, 180, 60 }, deck = pine, trim = white }, { 58, 60, 68 }, "pots"),
  trade("the long haul", "SKJÆRVIK", 7, 60, { { 3385, -543 }, { 3369, -559 }, { 3209, -607 }, { 3081, -575 },
    { 3017, -319 }, { 4697, 2449 }, { 4633, 2577 }, { 4521, 2657 } },
    { model = "workboat", length = 8.2, hull = { 30, 116, 134 }, deck = pine, trim = white }, { 206, 172, 118 }, "fish"),
  trade("the salt boat", "FISKEVÆR", 6.5, 50, { { 2316, -240 }, { 2860, 128 }, { 3260, 496 }, { 3788, 1056 },
    { 4700, 2432 }, { 4572, 2768 }, { 4412, 2832 }, { 4204, 2880 }, { 4012, 2816 }, { 3260, 1952 }, { 3068, 1952 },
    { 2972, 1760 }, { 2988, 1344 }, { 3068, 1200 }, { 3020, 768 } },
    { model = "workboat", length = 7.8, hull = { 196, 120, 60 }, deck = pine, trim = white }, { 250, 248, 238 }, "milk"),
  trade("the bathers' boat", "BADEHUS", 5, 40, { { 4859, -1599 }, { 4843, -1615 }, { 4843, -1647 }, { 4411, -1967 },
    { 3995, -1951 }, { 3851, -2031 }, { 3803, -2079 } },
    { model = "skiff", length = 5.4, hull = { 150, 214, 180 }, deck = pine, trim = white }, { 240, 140, 160 }, nil),
  trade("the outer fisher", "BÅTVIK", 6, 80, { { -479, 574 }, { -496, 650 }, { -624, 730 }, { -752, 666 },
    { -784, 554 }, { -784, 234 }, { -720, -1046 }, { -656, -1078 }, { -464, -1062 }, { 1296, -22 }, { 1328, 42 },
    { 1312, 170 } },
    { model = "workboat", length = 7.4, hull = { 255, 203, 40 }, deck = pine, trim = white }, { 62, 116, 168 }, "fish"),
  trade("the wood boat", "NOTHUS", 4.5, 50, { { 449, 1094 }, { 289, 758 }, { -63, 502 } },
    { model = "skiff", length = 5.8, hull = { 130, 94, 62 }, deck = pine, trim = white }, { 96, 140, 70 }, "planks")
}

-- What Pip says when the player's wake has rocked one of them. The villages' own boats have manners.boat.
local minds = {
  ["the milk boat"] = "manners.milk", ["the coal boat"] = "manners.coal", ["the herring boat"] = "manners.herring",
  ["the night fisher"] = "manners.night", ["the plank boat"] = "manners.plank", ["the guest boat"] = "manners.guest",
  ["the hurried boat"] = "manners.hurried", ["the pot boat"] = "manners.pot", ["the long haul"] = "manners.haul",
  ["the salt boat"] = "manners.salt", ["the bathers' boat"] = "manners.bathers", ["the outer fisher"] = "manners.outer",
  ["the wood boat"] = "manners.wood"
}

-- Liv brings the bread round the point. Odd hauls a net over the starboard gunwale.
-- The corks run out to a little red flag. Leave room on either side of his boat.
local yellow, red, green = { 255, 195, 32 }, { 224, 56, 38 }, { 36, 124, 112 }
local nets = {
  { 0, .35, -2.35, .1, 2.8, .1, pine }, { 0, 2.6, -2.68, .06, .48, .72, yellow },
  { 0, .2, -1.5, 1.4, .58, .92, green }, { 0, .78, -1.5, 1.45, .08, .96, white },
  { .94, .08, .4, .12, .68, 1.4, green }, { 3.55, .05, .4, 4.8, .07, .08, green },
  { 5.85, .08, .4, .08, 1.55, .08, iron }, { 5.85, 1, .05, .07, .58, .74, red }
}
for i = 0, 4 do
  nets[#nets + 1] = { 1.45 + 1.1 * i, -.14, .4, .5, .45, .42, i % 2 == 0 and red or yellow }
end
return { lent = lent, trade = traders, crew = crew, minds = minds, cast = {
  boat("tore's boat", "tore", 3790.8, -2185.9, 45, "agda", { model = "workboat", length = 6.2, hull = { 255, 203, 40 }, deck = pine, trim = white, boxes = lantern(-2.6) }),
  boat("his brother's boat", "brother", 3773, -2210.5, 105, "church", { model = "skiff", length = 4.6, hull = { 62, 116, 168 }, deck = pine, trim = white, boxes = lantern(-1.9) }),
  boat("agda's boat", "agda", 3794.9, -2190.2, 330, "tore", { model = "skiff", length = 6, hull = { 30, 116, 134 }, deck = pine, trim = white, boxes = lantern(-2.5) }),
  boat("the soup boat", "soup", 3774, -2207, 120, "black", { model = "skiff", length = 5.2, hull = { 240, 140, 160 }, deck = pine, trim = white, boxes = lantern(-2.2) }),
  boat("the other soup boat", "other", 3768, -2226, 45, "brother", { model = "skiff", length = 4.6, hull = { 150, 214, 180 }, deck = pine, trim = white, boxes = lantern(-1.9) }),
  boat("the church boat", "church", 3782, -2196, 0, "other", { model = "skiff", length = 4.6, hull = white, deck = pine, trim = black, boxes = lantern(-1.9) }),
  boat("ingrid's boat", "ingrid", 3777.2, -2177.5, 60, "ragna", { model = "workboat", length = 6.8, hull = { 206, 52, 60 }, deck = pine, trim = white, boxes = lantern(-2.9) }),
  boat("the grass boat", "grass", 3769, -2220, 135, "soup", { model = "skiff", length = 5.2, hull = { 150, 48, 40 }, deck = { 96, 140, 70 }, trim = white, boxes = lantern(-2.2) }),
  boat("ragna's boat", "ragna", 3784, -2181.7, 60, "ingrid", { model = "workboat", length = 6.8, hull = { 66, 128, 84 }, deck = pine, trim = white, boxes = lantern(-2.9) }),
  boat("the black boat", "black", 3779.5, -2199, 15, "grass", { model = "skiff", length = 5.2, hull = black, deck = pine, trim = { 255, 203, 40 }, boxes = lantern(-2.2) }),
  caller("halvard's boat", "halvard", 3763.7, -2165.1, 135, { { 3676, -2100 }, { 3740, -2142 }, { 3763.7, -2165.1 } },
    { model = "skiff", length = 4.2, engines = 0, hull = black, deck = { 74, 66, 60 }, trim = black }),
  caller("postman's boat", "postman", 3762.4, -2168.5, 105, { { 3664, -2190 }, { 3730, -2178 }, { 3762.4, -2168.5 } },
    { model = "skiff", length = 4.4, hull = { 200, 48, 38 }, deck = pine, trim = white, boxes = lantern(-1.8) }),
  { id = "lark", model = "skiff", name = "LARK", length = 5.6, hull = red, deck = pine, trim = white, hidden = true,
    berths = { berth("SALTVIKA", 18, -36, 157), berth("BÅTVIK", -500, 273, 245) },
    route = { speed = 9, points = { { 18, -36 }, { 43, 26 }, { 47, 53 }, { 34, 128 }, { 7, 182 },
      { -38, 229 }, { -117, 283 }, { -182, 308 }, { -234, 296 }, { -340, 241 }, { -436, 244 }, { -480, 252 }, { -491, 268 }, { -500, 273 } } },
    boxes = { { 0, .28, -2.3, .09, 2.55, .09, iron }, { 0, 2.21, -2.8, .07, .6, 1, red },
      { 0, 2.4, -2.81, .08, .18, 1, white }, { 0, .2, 1, 1.12, .58, 1.2, pine },
      { 0, .78, 1, 1.16, .08, 1.26, white }, { 0, .86, 1, .88, .46, .96, pine } } },
  { id = "sprat", model = "skiff", name = "SPRAT", length = 6, beam = 2.15, hull = green, deck = pine,
    trim = yellow, hidden = true, boxes = nets,
    berths = { berth("BÅTVIK", -286, 264, 90), berth("SALTVIKA", -111, 296, 270) } }
} }
