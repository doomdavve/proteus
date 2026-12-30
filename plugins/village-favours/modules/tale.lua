-- The long story, link by link, beside the favours. The words are in modules/chapters.lua, and the
-- answers about the letter in modules/talk.lua. Nothing here sends a command: main.lua does.
--
-- It is told only where all its villages have people. Each link that is closed is a story DONE, so
-- that people.lua and talk.lua can go by it:
--   exhibition  a favour: the cod is in Gjestehavn. He asks at a later call, and s.tale begins.
--   picture     seven villages have seen the photograph
--   wrote       he has said that he did ask them, by letter
--   herring     Tore has told of the paper in the herring
--   letter      Ragna has opened it
--   postman     the man with the rod has seen the letter, and has put down the rod
-- From there on it is modules/known.lua that tells it, and once everybody is ready modules/party.lua;
-- every question here is passed on.
-- s.tale = { SEEN, ASKED = by village; HOLE: they have looked at the back of the letter }.
local words, known, party = require("chapters"), require("known"), require("party")
local HOST, TORE, RAGNA, ROD = "GJESTEHAVN", "SALTVIKA", "FISKEVÆR", "SILDVIK"
local SEVEN = { TORE, "HAVNHOLMEN", "KIRKEVIK", "NORDVÅG", "GRYTHOLMEN", "SKJÆRVIK", RAGNA }

local tale = {}

function tale.possible(places)
  local n = 0
  for _, p in ipairs(places) do
    if p.people > 0 and (words.looks[p.name] or p.name == HOST or p.name == ROD) then n = n + 1 end
  end
  return n == #SEVEN + 2
end

-- Who tells it by now, when that is not this module.
local function later(s)
  return s.done.ready and party or s.done.postman and known or nil
end

-- What is next: "paper", "show", "tell", "ask", "jar", "letter", "postman", or nothing yet.
function tale.step(s)
  local done = s.done
  if not done.exhibition then return end
  return not s.tale and "paper" or not done.picture and "show" or not done.wrote and "tell"
    or not done.herring and "ask" or not done.letter and "jar" or not done.postman and "letter"
    or "postman"
end

local function count(set)
  local n = 0
  for _, name in ipairs(SEVEN) do n = n + (set[name] and 1 or 0) end
  return n
end

-- On calling at a place, where they have SAID something already or not: what is said there once.
function tale.called(s, at, said)
  s.not_today = nil
  if later(s) then
    s.tale = s.tale or { seen = {}, asked = {} }
    return later(s).called(s, at, said)
  end
  local step = tale.step(s)
  if step == "paper" and at == HOST then s.found = true end
  local words_here = words.greetings[step] and words.greetings[step][at]
  if said or not words_here then return said end
  local key = step .. " " .. at
  s.greeted = s.greeted or {}
  if s.greeted[key] then return end
  s.greeted[key] = true
  return words_here
end

-- They have sailed.
function tale.left(s)
  if later(s) and s.tale then later(s).left(s) end
end

-- What can be brought up at the place AT: the row's id and label, or nothing.
function tale.row(s, at)
  if later(s) then return later(s).row(s, at) end
  local step, t = tale.step(s), s.tale
  local what
  if step == "paper" then
    what = at == HOST and s.found and not s.not_today and "paper"
  elseif step == "show" then
    what = (words.looks[at] or at == ROD) and not t.seen[at] and "show"
  elseif step == "tell" then
    what = at == HOST and "tell"
  elseif step == "jar" and at == RAGNA then
    what = "jar"
  elseif step == "ask" or step == "jar" then
    what = words.looks[at] and not t.asked[at] and "letter"
  elseif step == "letter" then
    what = at == ROD and "postman" or at == RAGNA and not t.hole and "back"
  end
  if what then return "tale_" .. what, words.labels[what] end
end

-- The row ID was chosen at the place AT: the scene that follows, or nothing. ABOUT(topic) is what
-- they answer there to a question about it. And whether they are the happier for it there.
function tale.choose(s, at, id, about)
  if later(s) and id ~= "tale_answer" then return later(s).choose(s, at, id) end
  local scenes, t = words.scenes, s.tale
  if id == "tale_paper" then
    return s.broke and s.broke.exhibition and scenes.paper_broken or scenes.paper
  elseif id == "tale_yes" then
    s.tale = { seen = {}, asked = {} }
    return scenes.yes
  elseif id == "tale_no" then
    s.not_today = true -- He asks again the next time.
    return scenes.no
  elseif id == "tale_show" and at == ROD then
    t.seen[at] = true
    return { words.rod_look }
  elseif id == "tale_show" then
    return { words.looks[at][1], { { id = "tale_evening", label = words.look_on }, scenes.tell[2][2] } }
  elseif id == "tale_evening" then
    t.seen[at] = true
    s.done.picture = count(t.seen) == #SEVEN or nil
    return { words.looks[at][2] }
  elseif id == "tale_tell" then
    s.done.wrote = true
    s.knows = s.knows or {}
    s.knows.letter = true
    s.recall = s.recall or {}
    s.recall[HOST] = { scenes.wife[3], scenes.wife[1] } -- For whoever does not stay to hear it.
    return scenes.tell
  elseif id == "tale_wife" then
    s.recall[HOST] = nil
    return scenes.wife
  elseif id == "tale_letter" then
    return { about("letter"), at == TORE and scenes.tore or nil }
  elseif id == "tale_tore" then
    return { about("letter") }
  elseif id == "tale_jar" then
    return scenes.jar
  elseif id == "tale_open" then
    s.done.letter = true
    return scenes.open
  elseif id == "tale_back" then
    t.hole = true
    return scenes.back
  elseif id == "tale_postman" then
    s.done.postman = true
    return scenes.postman
  elseif id == "tale_answer" then
    return scenes.answer
  end
end

-- Somebody at AT has been asked about TOPIC, by that row or among the other questions.
function tale.asked(s, at, topic)
  if later(s) then return later(s).asked(s, at, topic) end
  if topic ~= "letter" or not s.tale then return end
  s.tale.asked[at] = true
  if at == TORE then s.done.herring = true end
end

-- The lines in the notebook, each { label, number }: up to three, and any may be missing.
function tale.notes(s)
  if later(s) then return later(s).notes(s) end
  local step = tale.step(s)
  if step == "show" then
    local n = count(s.tale.seen)
    if n > 0 then return { { words.notes.shown, n } } end
  end
  local label = words.notes[step == "letter" and s.tale.hole and "hole" or step]
  return label and { { label } } or {}
end

-- Where the story goes on, as a list of { NAMES it may be, of which the nearest will do; what is
-- said of it, the HINT, if a name is not enough; HUSHED: that is all they get }.
function tale.goals(s)
  if later(s) then return later(s).goals(s) end
  local step, t = tale.step(s), s.tale
  local at = step == "paper" and HOST or step == "tell" and HOST or step == "jar" and RAGNA
    or step == "letter" and ROD
  local names = { at or nil }
  if step == "show" or step == "ask" then
    for _, name in ipairs(SEVEN) do
      if not (step == "show" and t.seen or t.asked)[name] then names[#names + 1] = name end
    end
  end
  -- One finds the postman; one is not sent to him.
  return #names > 0 and { { names = names, hint = words.hints[step], hushed = step == "letter" } } or {}
end

function tale.pip(s, name)
  if later(s) then return s.tale and later(s).pip(s, name) end
  local said = words.pip[tale.step(s)]
  return said and said[name]
end

tale.here = known.here
return tale
