-- Who lives where: { name, greeting, what they say to a friend, news }. News that somebody else there
-- tells is { their name, text }.
-- LOOKS finish "Look for ..."; PIP, KNOWN and FRIENDLY are the radio's words on the way in, with at
-- most 64 characters: to friends in that village, to anyone we have helped, and to any friends.
-- LATER has what takes the place of that once what a STORY carries has been fetched, and of the ASK
-- in modules/talk.lua. modules/changed.lua has more of them. WITHOUT is a story that must not have been told.
-- A place that VILLAGES does not name, as in the worlds that players make, gets one of STRANGERS.
local people = {
  looks = {
    SALTVIKA = "people.looks.saltvika",
    HAVNHOLMEN = "people.looks.havnholmen",
    KIRKEVIK = "people.looks.kirkevik",
    ["NORDVÅG"] = "people.looks.nordvag",
    GRYTHOLMEN = "people.looks.grytholmen",
    ["SKJÆRVIK"] = "people.looks.skjaervik",
    GJESTEHAVN = "people.looks.gjestehavn",
    ["FISKEVÆR"] = "people.looks.fiskevaer",
    SILDVIK = "people.looks.sildvik"
  },
  pip = {
    SALTVIKA = "people.pip.saltvika",
    HAVNHOLMEN = "people.pip.havnholmen",
    KIRKEVIK = "people.pip.kirkevik",
    ["NORDVÅG"] = "people.pip.nordvag",
    GRYTHOLMEN = "people.pip.grytholmen",
    ["SKJÆRVIK"] = "people.pip.skjaervik",
    GJESTEHAVN = "people.pip.gjestehavn",
    ["FISKEVÆR"] = "people.pip.fiskevaer",
    SILDVIK = "people.pip.sildvik"
  },
  known = {
    "people.known.1",
    "people.known.2"
  },
  friendly = {
    "people.friendly.1",
    "people.friendly.2",
    "people.friendly.3"
  },
  villages = {
    SALTVIKA = { "who.tore", "people.saltvika.hello",
      "people.saltvika.friend", {
      "people.saltvika.news1",
      "people.saltvika.news2",
      "people.saltvika.news3",
      "people.saltvika.news4" } },
    HAVNHOLMEN = { "who.agda",
      "people.havnholmen.hello",
      "people.havnholmen.friend", {
      "people.havnholmen.news1",
      "people.havnholmen.news2",
      "people.havnholmen.news3" } },
    KIRKEVIK = { "who.vicar", "people.kirkevik.hello",
      "people.kirkevik.friend", {
      "people.kirkevik.news1",
      "people.kirkevik.news2",
      "people.kirkevik.news3",
      "people.kirkevik.news4" } },
    ["NORDVÅG"] = { "who.ingrid", "people.nordvag.hello",
      "people.nordvag.friend", {
      "people.nordvag.news1",
      "people.nordvag.news2",
      "people.nordvag.news3" } },
    GRYTHOLMEN = { "who.cook", "people.grytholmen.hello",
      "people.grytholmen.friend", {
      "people.grytholmen.news1",
      "people.grytholmen.news2",
      "people.grytholmen.news3" } },
    ["SKJÆRVIK"] = { "who.halvard", "talk.says.cod.skjaervik.3", "people.skjaervik.friend", {
      "people.skjaervik.news1",
      "people.skjaervik.news2",
      "people.skjaervik.news3",
      "people.skjaervik.news4",
      "people.skjaervik.news5" } },
    GJESTEHAVN = { "who.host", "people.gjestehavn.hello",
      "people.gjestehavn.friend", {
      "people.gjestehavn.news1",
      "people.gjestehavn.news2",
      "people.gjestehavn.news3",
      { "who.wife", "people.gjestehavn.4.news2" },
      { "who.wife", "people.gjestehavn.news5" } } },
    ["FISKEVÆR"] = { "who.ragna",
      "people.fiskevaer.hello",
      "people.fiskevaer.friend", {
      "people.fiskevaer.news1",
      "people.fiskevaer.news2",
      "people.fiskevaer.news3",
      "people.fiskevaer.news4" } },
    -- He talks about fishing. Everybody else says what he is.
    SILDVIK = { "who.rod", "people.sildvik.hello",
      "people.sildvik.friend", {
      "people.sildvik.news1",
      "people.sildvik.news2",
      "people.sildvik.news3",
      "people.sildvik.news4" } }
  },
  later = {
    { story = "exhibition",
      looks = { ["NORDVÅG"] = "people.later.exhibition.looks.nordvag" },
      pip = { ["NORDVÅG"] = "people.later.exhibition.pip.nordvag" },
      villages = {
        ["NORDVÅG"] = { "who.ingrid", "people.later.exhibition.nordvag.hello",
          "people.later.exhibition.nordvag.friend", {
          "people.later.exhibition.nordvag.news1",
          "people.nordvag.news2",
          "people.nordvag.news3" } } } },
    -- He has seen the letter. His rod is on the jetty.
    { story = "postman",
      looks = { SILDVIK = "people.later.postman.looks.sildvik" },
      pip = { SILDVIK = "people.later.postman.pip.sildvik" },
      ask = { SILDVIK = "people.later.postman.ask.sildvik" },
      villages = {
        SILDVIK = { "who.postman", "people.later.postman.sildvik.hello",
          "people.later.postman.sildvik.friend", {
          "people.later.postman.sildvik.news1",
          "people.later.postman.sildvik.news2",
          "people.later.postman.sildvik.news3",
          "people.later.postman.sildvik.news4" } } } }
  },
  strangers = {
    { "who.bucket", "people.strangers.hello",
      "people.strangers.friend", {
      "people.strangers.news1",
      "people.strangers.news2" } },
    { "who.nets", "people.strangers.2.hello",
      "people.strangers.2.friend", {
      "people.strangers.2.news1",
      "people.strangers.2.news2" } },
    { "who.children", "people.strangers.3.hello",
      "people.strangers.3.friend", {
      "people.strangers.3.news1",
      "people.strangers.3.news2" } }
  }
}

for _, more in ipairs(require("changed")) do people.later[#people.later + 1] = more end
return people
