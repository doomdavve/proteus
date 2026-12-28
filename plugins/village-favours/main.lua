-- Who you meet when you call at a place in a generated world, and what they say.
-- The game reports place.called and place.left, and quay.select for a chosen row.
-- A name that is not in PEOPLE, as in the worlds that players make, gets one of STRANGERS.
local PEOPLE = {
  SALTVIK = { "TORE, FISHERMAN", "Home again. Your coffee is where you left it. It has a skin now.", {
    "The cod were here this morning. They left when they heard you coming.",
    "My wife says I talk to the fish. The fish have never complained.",
    "I painted the boathouse red. It was red before, but now it is on purpose." } },
  HAMNHOLM = { "AGDA, LIGHTHOUSE KEEPER", "Mind the step. There is no step, but people like to be warned.", {
    "The light goes round all night. So does the cat.",
    "A ship thanked me on the radio in 1987. I have it written down.",
    "Blue houses, white houses. We had a vote. Nobody has mentioned it since." } },
  KYRKVIK = { "THE VICAR", "Welcome. The service is over, unless you want one.", {
    "The bell is a little flat. We pray for it.",
    "Eleven came on Sunday. Four of them were gulls.",
    "Someone has moss on their roof and pride in their heart. I name no names. It is Nordvag." } },
  NORDVAG = { "BIG INGRID", "Have you seen the cod? Of course you have seen the cod.", {
    "It is the biggest ever landed. We measured it from the far end.",
    "We mow the roof on Thursdays. Last week the sheep did it.",
    "A man from Skarvik said it was plaster. He swam home." } },
  GRYTHOLM = { "THE COOK", "Sit down. There is soup. There is always soup.", {
    "The pot has not been empty since 1911. Nor washed.",
    "The secret is salt. The sea does most of the work.",
    "Pink house, yellow house. We ran out of quarrel before we ran out of paint." } },
  SKARVIK = { "OLD HALVARD", "Hm.", {
    "Tar. That is what a house wants. Tar.",
    "The cormorant has been drying its wings since Easter. We think it is showing off.",
    "It is plaster, you know. The cod." } },
  GASTHAMN = { "THE HARBOUR MASTER", "Guests! We have a harbour for that. This is it.", {
    "Mooring is free. Leaving is also free. I have not found the business in it yet.",
    "The guest book has one name in it. It is mine." } },
  FISKELAGE = { "RAGNA, FISH BUYER", "If you are selling, it is a bad year. If you are buying, it is a good one.", {
    "I pay by the kilo and listen for free.",
    "The scales are honest. It is the fishermen that vary." } }
}
local STRANGERS = {
  { "A MAN WITH A BUCKET", "Oh! A visitor. I will tell the others when I find them.", {
    "Nothing ever happens here. You are the news.",
    "The bucket? It is for later." } },
  { "A WOMAN MENDING NETS", "Hold this end. No, the other end. Thank you.", {
    "A net is only holes, tied together. I try not to think about it.",
    "The wind will turn tomorrow. Or it will not. I am right every time." } },
  { "TWO CHILDREN", "Is that your boat? Is it fast? Can we have it?", {
    "Grandfather says there is a serpent. He says it when it is bedtime.",
    "We waved at you. You have to wave back. It is the law." } }
}
local WINDS = { "north", "north-east", "east", "south-east", "south", "south-west", "west",
                "north-west" }

local function find(places, name)
  for i, p in ipairs(places) do
    if p.name == name then return p, i end
  end
end

local function person(places, name)
  local _, i = find(places, name)
  return PEOPLE[name] or STRANGERS[(i or 1) % #STRANGERS + 1]
end

local function shown(name)
  return name:sub(1, 1) .. name:sub(2):lower()
end

-- The nearest place with people that is not on the player's chart yet.
local function directions(places, from)
  local best, least
  for _, p in ipairs(places) do
    local away = math.sqrt((p.east - from.east) ^ 2 + (p.north - from.north) ^ 2)
    if not p.seen and p.people > 0 and (not least or away < least) then best, least = p, away end
  end
  if not best then
    return "You have seen every place there is. I would sit down for a while."
  end
  local turn = math.atan(best.east - from.east, best.north - from.north) / (2 * math.pi)
  local wind = WINDS[math.floor(turn * 8 + .5) % 8 + 1]
  local far = least < 900 and "Just round the corner" or least < 2200 and "Not far"
    or "A proper trip"
  return "Have you been to " .. shown(best.name) .. "? Go " .. wind .. ". " .. far
    .. ". Mind the rocks, they were here first."
end

local function menu(c, who, text)
  local g = c.generation
  return {
    { kind = "quay.say", generation = g, who = who, text = text },
    { kind = "quay.row", generation = g, id = "news", label = "ANY NEWS?" },
    { kind = "quay.row", generation = g, id = "where", label = "WHERE SHOULD I GO?" },
    { kind = "quay.row", generation = g, id = "bye", label = "GOODBYE" }
  }
end

return {
  free = { version = 1 },
  init = function(c)
    return { heard = {} }, {}
  end,
  update = function(c, s)
    local commands = {}
    for _, e in ipairs(c.events) do
      if e.kind == "place.called" then
        s.at = e.id
        local place = find(c.places, e.id)
        if place and place.people > 0 then
          local p = person(c.places, e.id)
          commands = menu(c, p[1], p[2])
        else
          commands = {
            { kind = "quay.say", generation = c.generation, who = "A NOTE ON THE DOOR",
              text = "Gone fishing. If you are the postman, so are you." },
            { kind = "quay.row", generation = c.generation, id = "bye", label = "LEAVE IT THERE" }
          }
        end
      elseif e.kind == "place.left" then
        s.at = nil
        commands = { { kind = "quay.close", generation = c.generation } }
      elseif e.kind == "quay.select" and s.at then
        local p = person(c.places, s.at)
        if e.id == "news" then
          local n = s.heard[s.at] or 0
          s.heard[s.at] = n + 1
          commands = menu(c, p[1], p[3][n % #p[3] + 1])
        elseif e.id == "where" then
          commands = menu(c, p[1], directions(c.places, find(c.places, s.at)))
        end
      end
    end
    return s, commands
  end
}
