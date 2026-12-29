-- LENT is what a village lets a well-known sailor have, in the format of scene.work.boats.
-- PLAN B is steadier than she is fast: about 24 knots, and room behind the wheelhouse. She turns
-- like the cabin boat; a longer support_fore makes her stiff, and a wider support_across lean.
local lent = {
  { id = "plan_b", model = "workboat", length = 9.4, beam = 3.2, name = "PLAN B",
    hull = { 196, 58, 44 }, deck = { 206, 172, 118 },
    trim = { 250, 240, 214 },
    handling = { thrust = 5.5, yaw_inertia = 4, support_fore = 2.6, support_across = .9,
      pitch_inertia = 6.5, roll_inertia = 1.2, engine_arm = 3.9, lateral_grip = .8,
      max_engine_angle = .62, wake_scale = 1.3, planing = { enter = 7.5, exit = 6 } } }
}

-- CAST are the villages' own, which are only looked at. modules/guests.lua says when they are where.
-- Berth 1 is at home, 2 is at the party, and 3 is where it was the morning after: they all went home
-- in the wrong one, except for Halvard, who rowed. His berth 1 and the postman's are out at sea, and
-- a route leads in from there. The moored boats of the world itself lie in between, so a new berth has
-- to be tried out: tests/session/validate_village_party.c does.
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
local function boat(id, mine, x, z, heading, wrong, look)
  look.id, look.hidden = id, true
  look.berths = { home[mine], berth(HOST, x, z, heading), home[wrong] }
  look.berths[2].by = { 3740, -2176 } -- Round the end of the longest jetty, for whoever comes from the south.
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

return { lent = lent, cast = {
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
    { model = "skiff", length = 4.4, hull = { 200, 48, 38 }, deck = pine, trim = white, boxes = lantern(-1.8) })
} }
