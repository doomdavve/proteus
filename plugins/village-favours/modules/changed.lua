-- What people say once their letter has come, once a confession has been heard, when everybody is
-- READY, and after the PARTY: more of people.lua's LATER, in its format. The last one that fits
-- takes the place of those before it, so they are in the order of the story.
return {
  { story = "letters",
    ask = { SILDVIK = "people.later.postman.ask.sildvik" },
    pip = { SILDVIK = "later.letters.pip.sildvik" },
    villages = {
      SILDVIK = { "who.postman", "later.letters.sildvik.hello",
        "later.letters.sildvik.friend", {
        "later.letters.sildvik.news1",
        "later.letters.sildvik.news2",
        "people.later.postman.sildvik.news1",
        "later.letters.sildvik.news4" } } } },

  { story = "read SALTVIKA", villages = {
    SALTVIKA = { "who.tore", "later.read_saltvika.saltvika.hello",
      "later.read_saltvika.saltvika.friend", {
      "later.read_saltvika.saltvika.news1",
      "later.read_saltvika.saltvika.news2",
      "later.read_saltvika.saltvika.news3",
      "people.saltvika.news4" } } } },

  { story = "read HAVNHOLMEN", villages = {
    HAVNHOLMEN = { "who.agda", "later.read_havnholmen.havnholmen.hello",
      "later.read_havnholmen.havnholmen.friend", {
      "later.read_havnholmen.havnholmen.news1",
      "later.read_havnholmen.havnholmen.news2",
      "later.read_havnholmen.havnholmen.news3" } } } },

  { story = "read KIRKEVIK", villages = {
    KIRKEVIK = { "who.vicar", "later.read_kirkevik.kirkevik.hello",
      "later.read_kirkevik.kirkevik.friend", {
      "later.read_kirkevik.kirkevik.news1",
      "later.read_kirkevik.kirkevik.news2",
      "later.read_kirkevik.kirkevik.news3" } } } },

  { story = "read NORDVÅG",
    ask = { ["NORDVÅG"] = "later.read_nordvag.ask.nordvag" },
    villages = {
      ["NORDVÅG"] = { "who.ingrid", "later.read_nordvag.nordvag.hello",
        "later.read_nordvag.nordvag.friend", {
        "later.read_nordvag.nordvag.news1",
        "later.read_nordvag.nordvag.news2",
        "later.read_nordvag.nordvag.news3" } } } },

  { story = "read GRYTHOLMEN", villages = {
    GRYTHOLMEN = { "who.cook", "later.read_grytholmen.grytholmen.hello",
      "later.read_grytholmen.grytholmen.friend", {
      "later.read_grytholmen.grytholmen.news1",
      "later.read_grytholmen.grytholmen.news2",
      "later.read_grytholmen.grytholmen.news3" } } } },

  { story = "read SKJÆRVIK", villages = {
    ["SKJÆRVIK"] = { "who.halvard", "later.read_skjaervik.skjaervik.hello", "later.read_skjaervik.skjaervik.friend", {
      "later.read_skjaervik.skjaervik.news1",
      "later.read_skjaervik.skjaervik.news2",
      "later.read_skjaervik.skjaervik.news3",
      "later.read_skjaervik.skjaervik.news4" } } } },

  { story = "read FISKEVÆR", villages = {
    ["FISKEVÆR"] = { "who.ragna", "later.read_fiskevaer.fiskevaer.hello",
      "later.read_fiskevaer.fiskevaer.friend", {
      "later.read_fiskevaer.fiskevaer.news1",
      "later.read_fiskevaer.fiskevaer.news2",
      "later.read_fiskevaer.fiskevaer.news3" } } } },

  -- She sits. The hooks polish themselves.
  { story = "laugh",
    pip = { ["NORDVÅG"] = "later.laugh.pip.nordvag" },
    villages = {
      ["NORDVÅG"] = { "who.ingrid", "later.laugh.nordvag.hello",
        "later.laugh.nordvag.friend", {
        "later.laugh.nordvag.news1",
        "later.laugh.nordvag.news2",
        "later.laugh.nordvag.news3",
        "later.laugh.nordvag.news4" } } } },

  { story = "goodnight",
    pip = { HAVNHOLMEN = "later.goodnight.pip.havnholmen" },
    villages = {
      HAVNHOLMEN = { "who.agda", "later.goodnight.havnholmen.hello",
        "later.goodnight.havnholmen.friend", {
        "later.goodnight.havnholmen.news1",
        "later.goodnight.havnholmen.news2",
        "later.goodnight.havnholmen.news3" } } } },

  -- Everything has been told, and nobody likes to go first.
  { story = "ready",
    ask = { ["SKJÆRVIK"] = "later.ready.ask.skjaervik" },
    pip = {
      SALTVIKA = "later.ready.pip.saltvika",
      HAVNHOLMEN = "later.ready.pip.havnholmen",
      KIRKEVIK = "later.ready.pip.kirkevik",
      ["NORDVÅG"] = "later.ready.pip.nordvag",
      GRYTHOLMEN = "later.ready.pip.grytholmen",
      ["SKJÆRVIK"] = "later.ready.pip.skjaervik",
      GJESTEHAVN = "later.ready.pip.gjestehavn",
      ["FISKEVÆR"] = "later.ready.pip.fiskevaer",
      SILDVIK = "later.ready.pip.sildvik"
    },
    villages = {
      SALTVIKA = { "who.tore", "later.ready.saltvika.hello",
        "later.ready.saltvika.friend", {
        "later.ready.saltvika.news1",
        "later.ready.saltvika.news2",
        "later.ready.saltvika.news3" } },
      HAVNHOLMEN = { "who.agda", "later.ready.havnholmen.hello",
        "later.ready.havnholmen.friend", {
        "later.ready.havnholmen.news1",
        "later.ready.havnholmen.news2",
        "later.ready.havnholmen.news3" } },
      KIRKEVIK = { "who.vicar", "later.ready.kirkevik.hello",
        "later.ready.kirkevik.friend", {
        "later.ready.kirkevik.news1",
        "later.ready.kirkevik.news2",
        "later.ready.kirkevik.news3" } },
      ["NORDVÅG"] = { "who.ingrid", "later.ready.nordvag.hello",
        "later.ready.nordvag.friend", {
        "later.ready.nordvag.news1",
        "later.ready.nordvag.news2",
        "later.ready.nordvag.news3" } },
      GRYTHOLMEN = { "who.cook", "later.ready.grytholmen.hello",
        "later.ready.grytholmen.friend", {
        "later.ready.grytholmen.news1",
        "later.ready.grytholmen.news2",
        "later.ready.grytholmen.news3" } },
      ["SKJÆRVIK"] = { "who.halvard", "later.ready.skjaervik.hello", "later.ready.skjaervik.friend", {
        "later.ready.skjaervik.news1",
        "later.ready.skjaervik.news2",
        "later.ready.skjaervik.news3" } },
      GJESTEHAVN = { "who.host", "later.ready.gjestehavn.hello",
        "later.ready.gjestehavn.friend", {
        "later.ready.gjestehavn.news1",
        "later.ready.gjestehavn.news2",
        { "who.wife", "later.ready.gjestehavn.news3" },
        { "who.wife", "later.ready.gjestehavn.4.news2" } } },
      ["FISKEVÆR"] = { "who.ragna", "later.ready.fiskevaer.hello",
        "later.ready.fiskevaer.friend", {
        "later.ready.fiskevaer.news1",
        "later.ready.fiskevaer.news2",
        "later.ready.fiskevaer.news3" } },
      SILDVIK = { "who.postman", "later.ready.sildvik.hello",
        "later.ready.sildvik.friend", {
        "later.ready.sildvik.news1",
        "later.ready.sildvik.news2",
        "later.ready.sildvik.news3" } }
    } },

  -- They have all been to a party, and gone home from it in each other's boats, with each other's
  -- chairs: modules/boats.lua and modules/chairs.lua say whose is where. There are visitors now, who
  -- tell some of it.
  { story = "party",
    ask = { GRYTHOLMEN = "later.party.ask.grytholmen", SILDVIK = "later.party.ask.sildvik" },
    looks = { GJESTEHAVN = "later.party.looks.gjestehavn" },
    pip = {
      SALTVIKA = "later.party.pip.saltvika",
      HAVNHOLMEN = "later.party.pip.havnholmen",
      KIRKEVIK = "later.party.pip.kirkevik",
      ["NORDVÅG"] = "later.party.pip.nordvag",
      GRYTHOLMEN = "later.party.pip.grytholmen",
      ["SKJÆRVIK"] = "later.party.pip.skjaervik",
      GJESTEHAVN = "later.party.pip.gjestehavn",
      ["FISKEVÆR"] = "later.party.pip.fiskevaer",
      SILDVIK = "later.party.pip.sildvik"
    },
    villages = {
      SALTVIKA = { "who.tore", "later.party.saltvika.hello",
        "later.party.saltvika.friend", {
        "later.party.saltvika.news1",
        "later.party.saltvika.news2",
        { "who.cook", "later.party.saltvika.news3" },
        "later.party.saltvika.news4",
        "later.party.saltvika.news5" } },
      HAVNHOLMEN = { "who.agda", "later.party.havnholmen.hello",
        "later.party.havnholmen.friend", {
        "later.party.havnholmen.news1",
        "later.party.havnholmen.news2",
        { "who.tore", "later.party.havnholmen.news3" },
        "later.party.havnholmen.news4",
        "later.party.havnholmen.news5" } },
      KIRKEVIK = { "who.vicar", "later.party.kirkevik.hello",
        "later.party.kirkevik.friend", {
        "later.party.kirkevik.news1",
        "later.party.kirkevik.news2",
        "later.party.kirkevik.news3",
        { "who.ingrid", "later.party.kirkevik.4.news2" },
        "later.party.kirkevik.news5" } },
      ["NORDVÅG"] = { "who.ingrid", "later.party.nordvag.hello",
        "later.party.nordvag.friend", {
        "later.party.nordvag.news1",
        { "who.ragna", "later.party.nordvag.news2" },
        "later.party.nordvag.news3",
        "later.party.nordvag.news4",
        "later.party.nordvag.news5" } },
      GRYTHOLMEN = { "who.cook", "later.party.grytholmen.hello",
        "later.party.grytholmen.friend", {
        "later.party.grytholmen.news1",
        "later.party.grytholmen.news2",
        { "who.tore", "later.party.grytholmen.news3" },
        "later.party.grytholmen.news4",
        "later.party.grytholmen.news5" } },
      ["SKJÆRVIK"] = { "who.halvard", "later.party.skjaervik.hello", "later.party.skjaervik.friend", {
        "later.party.skjaervik.news1",
        "later.party.skjaervik.news2",
        { "who.cook", "later.party.skjaervik.news3" },
        "later.party.skjaervik.news4",
        "later.party.skjaervik.news5" } },
      GJESTEHAVN = { "who.host", "later.party.gjestehavn.hello",
        "later.party.gjestehavn.friend", {
        { "who.wife", "later.party.gjestehavn.news2" },
        "later.party.gjestehavn.news2_2",
        { "who.wife", "later.party.gjestehavn.news3" },
        "later.party.gjestehavn.news4",
        { "who.wife", "later.party.gjestehavn.news5" } } },
      ["FISKEVÆR"] = { "who.ragna", "later.party.fiskevaer.hello",
        "later.party.fiskevaer.friend", {
        "later.party.fiskevaer.news1",
        "later.party.fiskevaer.news2",
        { "who.wife", "later.party.fiskevaer.news3" },
        "later.party.fiskevaer.news4",
        "later.party.fiskevaer.news5" } },
      SILDVIK = { "who.postman", "later.party.sildvik.hello",
        "later.party.sildvik.friend", {
        "later.party.sildvik.news1",
        "later.party.sildvik.news2",
        { "who.host", "later.party.sildvik.news3" },
        "later.party.sildvik.news4",
        "later.party.sildvik.news5" } }
    },
    -- In the order of STRANGERS in modules/people.lua.
    strangers = {
      { "who.bucket", "later.party.strangers.hello",
        "later.party.strangers.friend", {
        "later.party.strangers.news1",
        "later.party.strangers.news2" } },
      { "who.nets", "later.party.strangers.2.hello",
        "later.party.strangers.2.friend", {
        "later.party.strangers.2.news1",
        "later.party.strangers.2.news2" } },
      { "who.children", "later.party.strangers.3.hello",
        "later.party.strangers.3.friend", {
        "later.party.strangers.3.news1",
        "later.party.strangers.3.news2" } }
    } },
  { story = "party", without = "piano",
    pip = { KIRKEVIK = "later.party.pip.kirkevik_2" },
    villages = {
      KIRKEVIK = { "who.vicar", "later.party.kirkevik.hello_2",
        "later.party.kirkevik.friend", {
        "later.party.kirkevik.news1",
        "later.party.kirkevik.news2",
        "later.party.kirkevik.news3_2",
        "later.party.kirkevik.news5" } } } }
}
