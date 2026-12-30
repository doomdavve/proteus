-- The words of the long story, which modules/tale.lua tells: docs/LOFOTEN_STORY.md, chapter 6.
-- Texts have at most 160 characters, labels 23 and the radio's words 64. Nobody ever says who did
-- it, and what everybody has on their conscience is only touched: it was a pity.
--
-- A SCENE is { text, rows, who, pip }: ROWS are the answers, or the ordinary menu; WHO is somebody
-- else there than the one who usually speaks; PIP is said on the boat's radio.
local GOODBYE = { id = "bye", label = "row.bye" }
local OFFER = { { id = "tale_yes", label = "tale.offer.yes.label" }, { id = "tale_no", label = "row.no" }, GOODBYE }

return {
  -- What the player may bring up, by the name that tale.lua has for it.
  labels = {
    paper = "tale.labels.paper",
    show = "tale.labels.show",
    tell = "tale.labels.tell",
    letter = "tale.labels.letter",
    jar = "tale.labels.jar",
    back = "tale.labels.back",
    postman = "tale.labels.postman"
  },

  -- The notebook, by step.
  notes = {
    show = "tale.notes.show",
    shown = "tale.notes.shown", -- And how many.
    tell = "tale.notes.tell",
    ask = "tale.notes.ask",
    jar = "tale.notes.jar",
    letter = "favour.small.a_letter.label",
    hole = "tale.notes.hole"
  },

  scenes = {
    -- The cod came whole, or it did not.
    paper = { "tale.paper", OFFER },
    paper_broken = { "tale.paper_broken", OFFER },
    yes = { "tale.yes",
      { { id = "bye", label = "row.on_my_way" } } },
    no = { "tale.no" },
    tell = { "tale.tell",
      { { id = "tale_wife", label = "tale.tell.2.wife.label" }, GOODBYE } },
    wife = { "tale.wife", nil, "who.wife" },
    tore = { { id = "tale_tore", label = "tale.tore.tore.label" }, GOODBYE },
    jar = { "tale.jar",
      { { id = "tale_open", label = "tale.jar.2.open.label" }, GOODBYE } },
    open = { "tale.open",
      { { id = "tale_back", label = "tale.labels.back" }, GOODBYE } },
    back = { "tale.back",
      { GOODBYE }, nil, "tale.back.pip" }, -- A short menu does not cover the radio's words.
    postman = { "tale.postman",
      { { id = "tale_answer", label = "tale.postman.2.answer.label" }, GOODBYE } },
    answer = { "tale.answer" }
  },

  -- Seven villages see the picture: first a long look, and then, asked what it was like, the rest.
  look_on = "tale.look_on",
  looks = {
    SALTVIKA = { "tale.looks.saltvika.1",
      "tale.looks.saltvika.2" },
    HAVNHOLMEN = { "tale.looks.havnholmen.1",
      "tale.looks.havnholmen.2" },
    KIRKEVIK = { "tale.looks.kirkevik.1",
      "tale.looks.kirkevik.2" },
    ["NORDVÅG"] = { "tale.looks.nordvag.1",
      "tale.looks.nordvag.2" },
    GRYTHOLMEN = { "tale.looks.grytholmen.1",
      "tale.looks.grytholmen.2" },
    ["SKJÆRVIK"] = { "tale.looks.skjaervik.1",
      "tale.looks.skjaervik.2" },
    ["FISKEVÆR"] = { "tale.looks.fiskevaer.1",
      "tale.looks.fiskevaer.2" }
  },
  -- He is in it. He does not say so.
  rod_look = "tale.rod_look",

  -- Said once, on the first call at that step.
  greetings = {
    paper = { GJESTEHAVN = "tale.greetings.paper.gjestehavn" },
    show = { GJESTEHAVN = "tale.greetings.show.gjestehavn" },
    tell = { GJESTEHAVN = "tale.greetings.tell.gjestehavn" },
    ask = { GJESTEHAVN = "tale.greetings.ask.gjestehavn" },
    letter = {
      GJESTEHAVN = "tale.greetings.letter.gjestehavn",
      SALTVIKA = "tale.greetings.letter.saltvika",
      ["FISKEVÆR"] = "tale.greetings.letter.fiskevaer" }
  },

  -- What Pip says on the way in.
  pip = {
    tell = { GJESTEHAVN = "tale.pip.tell.gjestehavn" },
    jar = { ["FISKEVÆR"] = "tale.pip.jar.fiskevaer" },
    letter = { SILDVIK = "tale.pip.letter.sildvik" }
  },

  -- WHERE SHOULD I GO? with this in hand, where naming a village is not enough. GO is "Go north. Not
  -- far.", and WIND only the bearing.
  hints = {
    paper = "tale.hints.paper",
    tell = "tale.hints.tell",
    jar = "tale.hints.jar",
    -- As if it were the weather.
    letter = "tale.hints.letter"
  }
}
