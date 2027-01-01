-- Everyday life: people who have no part in the story and nothing to say. They are at home somewhere,
-- and have a day to get through, which their boats keep to by the world's clock. So whoever comes back
-- at the same hour finds them doing the same. An HOUR is when a boat is at the far end of its route:
-- it sets out from home in time for that, stays for REST, and is at home for the remainder of the day.
-- A minute here is an hour there. Where somebody has HOURS they are out between those, and indoors for the rest.
-- tests/session/validate_village_party.c looks over their berths and routes, and follows them for a day.
local boxes = require("boxes")
local c, at, chair, with, face = boxes.colours, boxes.at, boxes.chair, boxes.with, boxes.face
local boats, people, things = {}, {}, {}

local function berth(place, p, heading) return { place = place, x = p[1], z = p[2], heading = heading } end
local function boat(id, place, heading, look, route)
  look.id, look.route, look.sails = id, route, route and true or nil
  look.berths = { berth(place, route and route.points[1] or look.at, heading) }
  look.at = nil
  boats[#boats + 1] = look
end

-- Somebody in a boat or ashore. HAIR or a hat comes on top of a plain face.
local pale, tanned, brown, dark = { 236, 192, 164 }, { 222, 172, 140 }, { 168, 112, 78 }, { 112, 74, 54 }
local function nose(skin) return { skin[1] - 14, skin[2] - 24, skin[3] - 24 } end
local function one(who, skin, hat, coat, trousers)
  who.name = who.id:upper()
  who.skin, who.coat, who.trousers, who.size = skin, coat, trousers, who.size or 1.15
  who.head = face(nose(skin), hat)
  people[#people + 1] = who
  return who
end
local function aboard(id, who)
  who.aboard, who.x, who.y, who.z, who.heading = id, who.x or 0, who.y or .4, who.z or 0, who.heading or 0
  return who
end
local function cap(colour) return { { 0, .3, 0, .42, .14, .42, colour }, { 0, .28, .22, .32, .05, .16, colour } } end
local function straw(band) return { { 0, .29, 0, .72, .05, .72, { 226, 200, 130 } }, { 0, .33, 0, .4, .16, .4, { 226, 200, 130 } },
  { 0, .33, 0, .42, .05, .42, band } } end
local function hair(colour) return { { 0, .28, -.02, .38, .14, .38, colour }, { 0, .06, -.17, .38, .26, .08, colour } } end
local function plaits(colour) return with(hair(colour), { { -.21, -.06, -.04, .08, .3, .08, colour }, { .21, -.06, -.04, .08, .3, .08, colour } }) end
local vest = { { 0, .74, 0, .52, .44, .4, c.orange }, { 0, .9, .01, .54, .06, .41, c.white } }

-- SEILHAVN. The sailing school has three boats, a teacher, and the whole bay. Out in the morning and
-- home in the evening: each goes to and fro across the bay, has something to eat, and comes back.
local function pupil(id, hour, z, hull, skin, hat, points)
  table.insert(points, 1, { 4094.6, z })
  table.insert(points, 2, { 4099, z - 9 })
  boat(id, "SEILHAVN", 0, { model = "sailboat", length = 4.6, hull = hull, deck = c.pine, trim = c.white },
    { points = points, speed = 1.7, rest = 50, hour = hour })
  one(aboard(id, { id = id .. " pupil", manner = "sits", hours = { 6, 21 }, z = -1.1, size = .92 }), skin, hat, hull, c.navy).body = vest
end
pupil("the red pupil", 12.2, 2940, c.red, pale, plaits({ 214, 160, 84 }), { { 4112, 2915 }, { 4150, 2936 }, { 4158, 2904 },
  { 4118, 2892 }, { 4166, 2876 }, { 4182, 2912 }, { 4140, 2920 }, { 4128, 2876 }, { 4176, 2890 }, { 4160, 2926 }, { 4124, 2904 } })
pupil("the yellow pupil", 12.6, 2946.2, c.yellow, dark, hair(c.black), { { 4110, 2922 }, { 4104, 2886 }, { 4140, 2868 },
  { 4150, 2900 }, { 4112, 2906 }, { 4134, 2882 }, { 4172, 2902 }, { 4150, 2930 }, { 4120, 2916 }, { 4108, 2872 } })
pupil("the blue pupil", 12.9, 2952.4, c.blue, tanned, cap(c.white), { { 4116, 2934 }, { 4164, 2940 }, { 4190, 2920 },
  { 4152, 2912 }, { 4186, 2896 }, { 4196, 2930 }, { 4156, 2938 }, { 4130, 2926 }, { 4170, 2918 }, { 4144, 2894 } })
-- He stands up in the boat, which he tells them never to do.
boat("the teacher's boat", "SEILHAVN", 0, { model = "skiff", length = 4.8, hull = c.white, deck = c.pine, trim = c.navy,
    boxes = { { .3, .3, 1.1, .3, .34, .3, c.red }, { -.3, .3, 1.2, .5, .1, .5, c.orange } } },
  { points = { { 4094.6, 2958.8 }, { 4100.5, 2947 }, { 4102, 2922 }, { 4122, 2898 }, { 4146, 2908 }, { 4166, 2898 }, { 4172, 2882 }, { 4148, 2886 }, { 4132, 2900 },
    { 4140, 2914 } }, speed = 1.1, rest = 70, hour = 12.4 })
one(aboard("the teacher's boat", { id = "the teacher", hours = { 6, 21 }, manner = "conducts", z = -.5, size = 1.2 }), tanned,
  with(cap(c.navy), { { 0, .02, .17, .2, .08, .2, c.white } }), c.navy, c.white)

-- Out before anybody is up, home for dinner.
boat("the early fisher", "SEILHAVN", 180, { model = "workboat", length = 5.8, hull = { 66, 128, 84 }, deck = c.pine, trim = c.white,
    boxes = { { -.3, .4, .9, .6, .36, .8, c.pine }, { -.3, .74, .9, .5, .08, .7, { 170, 190, 204 } } } },
  { points = { { 4084, 2952 }, { 4076, 2960 }, { 4066, 2950 }, { 4064, 2915 }, { 4082, 2898 }, { 4130, 2856 }, { 4200, 2872 }, { 4226, 2934 } },
    speed = 3.5, rest = 300, hour = 6 })
one(aboard("the early fisher", { id = "early fisher", hours = { 4, 14 }, manner = "fishes", x = .4, z = -1.3, heading = 90 }), brown, cap({ 96, 110, 70 }), c.yellow, c.yellow)
  .hand = { { 0, -.5, .7, .05, 2.2, .05, c.pine, 55 }, { 0, -1.6, 1.6, .03, 2.4, .03, c.white } }

-- From Sildvik, every evening, in a clean shirt. The table at the end of the pier is laid for two.
boat("the evening boat", "SILDVIK", 200, { model = "runabout", length = 5.2, hull = { 240, 140, 160 }, deck = c.pine, trim = c.white },
  { points = { { 4352, 2800 }, { 4300, 2856 }, { 4210, 2862 }, { 4130, 2894 }, { 4104, 2912 }, { 4089.4, 2918.6 } },
    speed = 4, rest = 200, hour = 18 })
one(aboard("the evening boat", { id = "evening guest", hours = { 16, 0 }, manner = "waits", z = -.4 }), dark, hair(c.black), c.white, c.navy).hand = {
  { 0, -.1, .1, .05, .3, .05, { 72, 120, 66 } }, { 0, .18, .1, .24, .18, .24, c.red }, { .08, .3, .12, .12, .12, .12, c.yellow } }
one(at("SEILHAVN", 51.4, 1.5, 0, { id = "the one who waits", hours = { 16, 22 }, manner = "sits" }), pale, hair({ 150, 64, 40 }), { 30, 116, 134 }, { 30, 116, 134 })
things[#things + 1] = at("SEILHAVN", 51.4, 1.5, 0, { id = "seat for one", hours = { 16, 22 }, boxes = chair(1.05, c.white) })
things[#things + 1] = at("SEILHAVN", 51.4, .5, 90, { id = "table for two", hours = { 16, 22 }, boxes = {
  { 0, 0, 0, .1, .74, .1, c.iron }, { 0, .74, 0, .8, .06, .8, c.white }, { -.2, .8, .2, .22, .03, .22, c.blue }, { .2, .8, -.2, .22, .03, .22, c.blue },
  { 0, .8, 0, .08, .24, .08, { 255, 224, 130 }, 0, "glows" } } })

-- Across from the farm with the milk, and home with the gossip.
boat("the rowing boat", "SEILHAVN", 90, { model = "skiff", length = 4.2, engines = 0, hull = c.cream, deck = c.pine, trim = c.red,
    boxes = { { -.2, .3, -1.2, .36, .6, .36, c.iron }, { .25, .3, -1.25, .36, .6, .36, c.iron } } },
  { points = { { 3998, 2934 }, { 4030, 2940 }, { 4064, 2956 }, { 4083.6, 2963 } }, speed = .9, rest = 130, hour = 10.5 })
one(aboard("the rowing boat", { id = "the one with the milk", hours = { 7, 17 }, manner = "rows", z = -.1, heading = 180 }), pale, straw(c.red), { 150, 214, 180 }, c.navy)

-- Gone fishing, on his back with his boots up and his hat over his face. The rod lies over the side,
-- and the fish know. Nobody lies down among the manners, so he is a thing; nothing wakes him anyway.
boat("the boat at anchor", "SEILHAVN", 30, { at = { 4058, 2846 }, model = "skiff", length = 4.6, hull = { 130, 94, 62 }, deck = c.pine, trim = c.cream,
  boxes = { { 0, .3, 2, .08, .5, .08, c.iron } } })
things[#things + 1] = { id = "the angler", aboard = "the boat at anchor", x = 0, y = .2, z = -.1, heading = 0, boxes = {
  { 0, .34, -.8, .56, .86, .34, { 92, 110, 128 }, -50 }, { 0, .8, -.64, .7, .18, .22, { 74, 90, 108 }, 40 }, -- His arms are folded.
  { 0, .96, -1.3, .34, .36, .34, tanned, -50 }, { 0, .94, -1.44, .38, .2, .36, c.grey, -50 },
  { 0, 1.3, -1.14, .84, .06, .8, { 226, 200, 130 }, 40 }, { 0, 1.35, -1.06, .44, .22, .44, { 226, 200, 130 }, 40 },
  { 0, 1.32, -1.1, .47, .08, .47, c.red, 40 },
  { -.15, .1, .04, .24, 1.2, .24, c.navy, 68 }, { .15, .1, .04, .24, 1.2, .24, c.navy, 68 },
  { -.17, .72, .6, .24, .42, .24, c.black, -12 }, { .17, .72, .6, .24, .42, .24, c.black, 6 } } }
things[#things + 1] = { id = "the angler's rod", aboard = "the boat at anchor", x = 0, y = 0, z = .1, heading = 90, boxes = {
  { 0, -.32, 1.05, .09, 2.5, .09, c.pine, 67 }, { 0, .0, 2.2, .04, 1.4, .04, c.white },
  { 0, -.06, 2.2, .22, .22, .22, c.red }, { 0, .16, 2.2, .12, .12, .12, c.white } } }

-- On the jetties. The boat that is polished has never been out.
one(at("SEILHAVN", 11, 16.6, 90, { id = "the polisher", hours = { 8, 17 }, manner = "polishes" }), tanned, hair(c.grey), c.white, c.navy).hand
  = { { 0, -.12, .1, .3, .16, .1, c.yellow } }
things[#things + 1] = at("SEILHAVN", 9.4, 16, 90, { id = "polish", hours = { 8, 17 }, boxes = {
  { 0, 0, 0, .4, .4, .4, c.blue }, { .5, 0, .1, .16, .26, .16, c.brass }, { .72, 0, 0, .16, .26, .16, c.brass }, { .6, 0, -.3, .16, .26, .16, c.brass } } })
one(at("SEILHAVN", 27, -.7, 90, { id = "one neighbour", hours = { 9, 18 }, manner = "chats" }), brown, straw(c.blue), c.red, c.navy)
one(at("SEILHAVN", 27.1, .7, 270, { id = "the other one", hours = { 9, 18 }, manner = "chats" }), pale, hair(c.white), { 92, 110, 78 }, c.wood)
things[#things + 1] = at("SEILHAVN", 25.2, .1, 0, { id = "shopping", hours = { 9, 18 }, boxes = {
  { 0, 0, 0, .44, .4, .3, c.pine }, { .05, .36, 0, .1, .3, .1, { 222, 180, 110 } }, { -.1, .36, .02, .14, .18, .14, { 72, 140, 66 } } } })
-- Two who wait for somebody to fall in.
one(at("SEILHAVN", 14, 29.5, 20, { id = "first brother", hours = { 10, 20 }, manner = "sits", size = .9 }), tanned, cap(c.red), c.blue, c.navy)
one(at("SEILHAVN", 14, 30.9, 340, { id = "second brother", hours = { 10, 20 }, manner = "sits", size = .8 }), tanned, cap(c.blue), c.red, c.navy)
-- The sail of the fourth boat of the school. Nobody asks.
things[#things + 1] = at("SEILHAVN", 35, .9, 0, { id = "wet sail", boxes = {
  { -.8, 0, 0, .1, 2.2, .1, c.pine }, { .8, 0, 0, .1, 2.2, .1, c.pine }, { 0, 2.1, 0, 1.8, .06, .06, c.wood },
  { 0, .7, 0, 1.5, 1.4, .05, c.white }, { 0, 1.3, 0, 1.52, .2, .06, c.navy } } })

return { boats = boats, people = people, things = things }
