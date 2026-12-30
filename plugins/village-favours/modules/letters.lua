-- The words of the long story from the box under the bed until everybody is ready, which
-- modules/known.lua tells: docs/LOFOTEN_STORY.md, chapter 7. The limits are those of
-- modules/chapters.lua. Nobody but the cook, Ingrid and Halvard says what was in the soup, and not
-- before Halvard has been asked. He has said that it was good; until the party he does not say it again.
--
-- A PANEL is { text or a function of the state, rows, who = , pip = , sets = , up = }: ROWS are the
-- answers, or the ordinary menu; SETS closes a link; UP: Halvard stands up straight while it is shown.
local GOODBYE = { id = "bye", label = "row.bye" }
local function rows(id, label) return { { id = id, label = label }, GOODBYE } end
local function off(label) return { { id = "bye", label = label } } end

local ROD, HOST = "SILDVIK", "GJESTEHAVN"

return {
  -- The row of a link, by its id. A letter's is "read".
  labels = {
    letters = "letters.labels.letters",
    read = "letters.labels.read",
    bowls = "letters.labels.bowls",
    ate = "letters.labels.ate",
    cook = "letters.labels.cook",
    laugh = "letters.labels.laugh",
    margin = "letters.labels.margin",
    allowed = "letters.labels.margin",
    lamp = "letters.labels.lamp",
    wheel = "letters.labels.wheel",
    goodnight = "letters.labels.goodnight",
    blessing = "letters.labels.blessing"
  },

  -- What follows, by the place and the row that was chosen. A link begins with "tale_" and its id.
  panels = {
    [ROD] = {
      tale_letters = { "letters.rod.letters",
        rows("tale_nobody", "letters.rod.letters.row") },
      tale_nobody = { "letters.rod.nobody",
        rows("tale_meant", "letters.rod.nobody.row") },
      tale_meant = { "letters.rod.meant", rows("tale_take", "letters.rod.meant.row") },
      tale_take = { "letters.rod.take",
        off("row.on_my_way"), sets = "letters" }
    },
    SALTVIKA = {
      tale_read = { "letters.saltvika.read",
        rows("tale_again", "letters.saltvika.read.row") },
      tale_again = { "letters.saltvika.again",
        rows("tale_bowls", "letters.saltvika.again.row"), sets = "read" },
      tale_bowls = { "letters.saltvika.bowls", sets = "bowls" }
    },
    HAVNHOLMEN = {
      tale_read = { "letters.havnholmen.read",
        rows("tale_again", "letters.havnholmen.read.row") },
      tale_again = { "letters.havnholmen.again",
        rows("tale_bowls", "letters.saltvika.again.row"), sets = "read" },
      tale_bowls = { "letters.havnholmen.bowls", sets = "bowls" },
      tale_lamp = { "letters.havnholmen.lamp",
        rows("tale_coat", "letters.havnholmen.lamp.row") },
      tale_coat = { "letters.havnholmen.coat",
        rows("tale_port", "letters.havnholmen.coat.row") },
      tale_port = { "letters.havnholmen.port",
        rows("tale_never", "letters.havnholmen.port.row") },
      tale_never = { "letters.havnholmen.never",
        off("letters.havnholmen.never.row"), sets = "lamp" },
      tale_goodnight = { "letters.havnholmen.goodnight", rows("tale_notyou", "letters.havnholmen.goodnight.row") },
      tale_notyou = { "letters.havnholmen.notyou", rows("tale_twice", "letters.havnholmen.notyou.row") },
      tale_twice = { "letters.havnholmen.twice", rows("tale_sleep", "letters.havnholmen.twice.row") },
      tale_sleep = { "letters.havnholmen.sleep", off("letters.havnholmen.sleep.row"), sets = "goodnight" }
    },
    KIRKEVIK = {
      tale_read = { "letters.kirkevik.read",
        rows("tale_again", "letters.kirkevik.read.row") },
      tale_again = { "letters.kirkevik.again",
        rows("tale_bowls", "letters.saltvika.again.row"), sets = "read" },
      tale_bowls = { "letters.kirkevik.bowls", sets = "bowls" },
      tale_blessing = { "letters.kirkevik.blessing",
        rows("tale_held", "letters.kirkevik.blessing.row") },
      tale_held = { "letters.kirkevik.held", rows("tale_bless", "letters.kirkevik.held.row") },
      tale_bless = { "letters.kirkevik.bless",
        off("letters.kirkevik.bless.row"), sets = "blessing", pip = "letters.kirkevik.bless.pip" }
    },
    ["NORDVÅG"] = {
      tale_read = { "letters.nordvag.read", rows("tale_again", "letters.nordvag.read.row") },
      tale_again = { "letters.nordvag.again",
        rows("tale_chair", "letters.nordvag.again.row"), sets = "read" },
      tale_chair = { "letters.nordvag.chair" },
      tale_laugh = { "letters.nordvag.laugh", rows("tale_sorry", "letters.nordvag.laugh.row") },
      tale_sorry = { "letters.nordvag.sorry",
        rows("tale_ha", "letters.nordvag.sorry.row") },
      tale_ha = { "letters.nordvag.ha",
        rows("tale_three", "letters.nordvag.ha.row"), sets = "laugh", pip = "letters.nordvag.ha.pip" },
      tale_three = { function(s)
        local told = s.told and s.told.cod
        return told == "lie" and "letters.nordvag.three"
          or told == "truth" and "letters.nordvag.three_2"
          or s.broke and s.broke.exhibition and "letters.nordvag.three_3"
          or "letters.nordvag.three_4"
      end }
    },
    GRYTHOLMEN = {
      tale_read = { "letters.grytholmen.read", rows("tale_again", "letters.grytholmen.read.row") },
      tale_again = { "letters.grytholmen.again",
        rows("tale_chair", "letters.nordvag.again.row"), sets = "read" },
      tale_chair = { "letters.grytholmen.chair" },
      tale_cook = { "letters.grytholmen.cook",
        rows("tale_good", "letters.grytholmen.cook.row") },
      tale_good = { "letters.grytholmen.good",
        rows("tale_care", "letters.grytholmen.good.row") },
      tale_care = { "letters.grytholmen.care",
        rows("tale_ends", "tale.tell.2.wife.label") },
      tale_ends = { "letters.grytholmen.ends",
        rows("tale_dare", "letters.grytholmen.ends.row") },
      tale_dare = { "letters.grytholmen.dare",
        off("letters.grytholmen.dare.row"), sets = "cook" }
    },
    ["SKJÆRVIK"] = {
      tale_read = { "letters.skjaervik.read",
        rows("tale_again", "letters.saltvika.read.row") },
      tale_again = { "letters.skjaervik.again",
        rows("tale_chair", "letters.nordvag.again.row"), sets = "read" },
      tale_chair = { "letters.skjaervik.chair" },
      tale_ate = { "letters.skjaervik.ate",
        rows("tale_became", "letters.skjaervik.ate.row") },
      tale_became = { "letters.skjaervik.became", rows("tale_seven", "letters.skjaervik.became.row"), sets = "ate", up = true,
        pip = "letters.skjaervik.became.pip" },
      tale_seven = { function(s)
        return not s.done.soup and "letters.skjaervik.seven"
          or s.broke and s.broke.soup and "letters.skjaervik.seven_2"
          or "letters.skjaervik.seven_3"
      end },
      tale_allowed = { "silence", rows("tale_may", "letters.skjaervik.allowed.row") },
      tale_may = { function(s)
        return not s.done.soup and "letters.skjaervik.may"
          or s.broke and s.broke.soup and "letters.skjaervik.may_2"
          or "letters.skjaervik.may_3"
      end, off("letters.skjaervik.may.row"), sets = "allowed" }
    },
    ["FISKEVÆR"] = {
      tale_read = { "letters.fiskevaer.read",
        rows("tale_again", "letters.fiskevaer.read.row") },
      tale_again = { "letters.fiskevaer.again",
        rows("tale_bowls", "letters.fiskevaer.again.row"), sets = "read" },
      tale_bowls = { "letters.fiskevaer.bowls", sets = "bowls" },
      tale_margin = { "letters.fiskevaer.margin",
        rows("tale_scales", "letters.fiskevaer.margin.row") },
      tale_scales = { "letters.fiskevaer.scales",
        rows("tale_blot", "letters.kirkevik.read.row") },
      tale_blot = { "letters.fiskevaer.blot", sets = "margin" }
    },
    [HOST] = {
      tale_wheel = { "letters.host.wheel", rows("tale_evening", "letters.host.wheel.row") },
      tale_evening = { "letters.host.evening",
        rows("tale_organ", "letters.host.evening.row") },
      tale_organ = { "letters.host.organ",
        rows("tale_hums", "letters.host.organ.row"), sets = "wheel", next = "tale_hums" },
      tale_hums = { "letters.host.hums", who = "who.wife" }
    }
  },

  -- The notebook. The letters have a line of their own, and so do the cod and the lamp.
  notes = {
    letters = "letters.notes.letters",
    read = "letters.notes.read", -- And how many.
    bowls = "letters.notes.bowls",
    ate = "letters.notes.ate",
    cook = "letters.notes.cook",
    laugh = "letters.notes.laugh",
    both = "letters.notes.both",
    margin = "letters.notes.margin",
    allowed = "letters.notes.allowed",
    lamp = "letters.notes.lamp",
    wheel = "letters.notes.wheel",
    two = "letters.notes.two",
    goodnight = "letters.notes.goodnight",
    blessing = "letters.notes.blessing"
  },

  -- WHERE SHOULD I GO?, where naming a village is not enough. GO is "Go north. Not far."
  hints = {
    letters = "letters.hints.letters",
    bowls = "letters.hints.bowls",
    ate = "letters.hints.ate",
    cook = "letters.hints.cook",
    laugh = "letters.hints.laugh",
    margin = "letters.hints.margin",
    allowed = "letters.hints.allowed",
    lamp = "letters.hints.lamp",
    wheel = "letters.hints.wheel",
    goodnight = "letters.hints.goodnight",
    blessing = "letters.hints.blessing",
  },

  -- What Pip says on the way in, by link and place.
  pip = {
    letters = { SILDVIK = "letters.pip.letters.sildvik" },
    read = {
      SALTVIKA = "letters.pip.read.saltvika",
      HAVNHOLMEN = "letters.pip.read.havnholmen",
      KIRKEVIK = "letters.pip.read.kirkevik",
      ["NORDVÅG"] = "letters.pip.read.nordvag",
      GRYTHOLMEN = "letters.pip.read.grytholmen",
      ["SKJÆRVIK"] = "letters.pip.read.skjaervik",
      ["FISKEVÆR"] = "letters.pip.read.fiskevaer"
    },
    ate = { ["SKJÆRVIK"] = "letters.pip.ate.skjaervik" },
    cook = { GRYTHOLMEN = "letters.pip.cook.grytholmen" },
    laugh = { ["NORDVÅG"] = "letters.pip.laugh.nordvag" },
    margin = { ["FISKEVÆR"] = "letters.pip.margin.fiskevaer" },
    allowed = { ["SKJÆRVIK"] = "letters.pip.allowed.skjaervik" },
    lamp = { HAVNHOLMEN = "letters.pip.lamp.havnholmen" },
    wheel = { GJESTEHAVN = "letters.pip.wheel.gjestehavn" },
    goodnight = { HAVNHOLMEN = "letters.pip.goodnight.havnholmen" },
    blessing = { KIRKEVIK = "letters.pip.blessing.kirkevik" }
  },

  asleep = "letters.asleep",

  -- Said once, on a call after a link has been closed. The last one that fits is said, and those
  -- before it never.
  greetings = {
    { "letters", HOST, "letters.greetings.1" },
    { "delivered", HOST, "letters.greetings.2" },
    { "delivered", ROD, "letters.greetings.3" },
    { "laugh", "GRYTHOLMEN", "letters.greetings.4" },
    { "laugh", "SALTVIKA", "letters.greetings.5" },
    { "goodnight", "HAVNHOLMEN", "letters.greetings.6" },
    { "blessing", "KIRKEVIK", "letters.greetings.7" },
    { "margin", "FISKEVÆR", "letters.greetings.8" },
    { "ready", HOST, "letters.greetings.9" },
    { "ready", ROD, "letters.greetings.10" }
  },

  -- WHERE SHOULD I GO?, asked in the very place.
  here = "letters.here"
}
