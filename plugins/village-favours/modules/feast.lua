-- The words of the second party, which modules/party.lua tells: docs/LOFOTEN_STORY.md, chapter 8.
-- The limits are those of modules/chapters.lua. What happens between two sentences is seen, not
-- told; "..." is somebody who says nothing. Pip is not on the radio at the table, and nobody says why.
local HM, WIFE, INGRID, RAGNA = "who.host", "who.wife", "who.ingrid", "who.ragna"
local VICAR, COOK, TORE = "who.vicar", "who.cook", "who.tore"
local AGDA, HALVARD, POSTMAN = "who.agda", "who.halvard", "who.postman"

local function told(s, what) return s.told and s.told.cod == what end
local function broke(s, what) return s.broke and s.broke[what] end

return {
  -- In Grytholmen, when everybody is ready, and in Gjestehavn, when it has rung: { text or a
  -- function of the state, row, who, pip }. The row leads to the next one.
  ring = "feast.ring",
  ringing = {
    { "feast.ringing.1", "feast.ringing.1.row" },
    { function(s)
      return s.done.bell and "feast.ringing.2"
        or "feast.ringing.2_2"
    end, "feast.ringing.2.row" },
    { "feast.ringing.3", "feast.ringing.3.row" },
    { "feast.ringing.4", "feast.ringing.4.row",
      nil, "feast.ringing.4.pip" },
    { "feast.ringing.5" }
  },
  go = "feast.go",
  going = {
    { "feast.going.1", "feast.going.1.row" },
    { "feast.going.2", "feast.going.2.row" },
    { function(s)
      return s.job and "feast.going.3"
        or "feast.going.3_2"
    end, "feast.going.3.row" },
    { "silence", "feast.going.4.row", WIFE },
    { "feast.going.5", "feast.going.5.row", nil, "feast.going.5.pip" }
  },

  -- The villages: { what they say, row, what they answer when she has said it, row, Pip }.
  elsewhere = "feast.elsewhere", -- PLAN B, when it has rung.
  well = "feast.well",
  pause = "silence",
  fetch = {
    SALTVIKA = { "feast.fetch.saltvika.ready", "feast.fetch.saltvika.row",
      function(s)
        return s.done.cow and "feast.fetch.saltvika.comes"
          or "feast.fetch.saltvika.comes_2"
      end, "feast.fetch.saltvika.row2", "feast.fetch.saltvika.pip" },
    HAVNHOLMEN = { "feast.fetch.havnholmen.ready", "feast.fetch.havnholmen.row",
      function(s)
        return s.done.cow and "feast.fetch.havnholmen.comes"
          or "feast.fetch.havnholmen.comes_2"
      end,
      "feast.fetch.havnholmen.row2", "feast.fetch.havnholmen.pip" },
    KIRKEVIK = { "feast.fetch.kirkevik.ready", "feast.fetch.kirkevik.row",
      function(s)
        return s.done.piano and "feast.fetch.kirkevik.comes"
          or "feast.fetch.kirkevik.comes_2"
      end, "feast.fetch.kirkevik.row2" },
    ["NORDVÅG"] = { "feast.fetch.nordvag.ready", "feast.fetch.nordvag.row",
      "feast.fetch.nordvag.comes", "feast.fetch.nordvag.row2",
      "feast.fetch.nordvag.pip" },
    GRYTHOLMEN = { "feast.fetch.grytholmen.ready", "feast.fetch.grytholmen.row",
      "feast.fetch.grytholmen.comes", "feast.fetch.grytholmen.row2" },
    ["SKJÆRVIK"] = { "feast.fetch.skjaervik.ready", "feast.fetch.skjaervik.row",
      "feast.fetch.skjaervik.comes", "feast.fetch.skjaervik.row2",
      "feast.fetch.skjaervik.pip" },
    ["FISKEVÆR"] = { "feast.fetch.fiskevaer.ready", "feast.fetch.fiskevaer.row",
      "feast.fetch.fiskevaer.comes", "feast.fetch.fiskevaer.row2",
      "feast.fetch.fiskevaer.pip" }
  },
  -- Pip, when the pot is aboard, or the piano; and when both are.
  tide = { "feast.tide.1", "feast.tide.2" },
  -- What she says of it, after so many villages.
  islands = { [3] = "feast.islands.3",
    [7] = "feast.islands.7" },
  sail_on = "feast.sail_on",
  wife = "who.wife",

  -- Somewhere that has been fetched. She is the only one who can answer.
  seen = { "feast.seen.1", "feast.seen.2" },
  not_yet = "feast.not_yet", -- Halvard.
  race = "feast.race", -- Anybody else.
  only_looking = "feast.only_looking", -- The postman.
  tables = "feast.tables",
  notes_on_doors = { "who.note", "feast.notes_on_doors.2", SILDVIK = "feast.notes_on_doors.sildvik" },
  leave_note = "row.leave_note",
  -- She waits, and everybody goes home again for a while.
  resumes = "feast.resumes",
  waits = "feast.waits",

  pip = {
    ring = { GRYTHOLMEN = "feast.pip.ring.grytholmen" },
    go = { GJESTEHAVN = "feast.pip.go.gjestehavn" },
    out = {
      SALTVIKA = "feast.pip.out.saltvika",
      HAVNHOLMEN = "feast.pip.out.havnholmen",
      KIRKEVIK = "feast.pip.out.kirkevik",
      ["NORDVÅG"] = "feast.pip.out.nordvag",
      GRYTHOLMEN = "feast.pip.out.grytholmen",
      ["SKJÆRVIK"] = "feast.pip.out.skjaervik",
      ["FISKEVÆR"] = "feast.pip.out.fiskevaer",
      GJESTEHAVN = "feast.pip.out.gjestehavn" },
    fetched = "feast.pip.fetched",
    behind = "feast.pip.behind",
    all = "feast.pip.all",
    table = "feast.pip.table",
    mind = "feast.pip.mind",
    post = "feast.pip.post",
    back = "feast.pip.back",
    empty = "feast.pip.empty"
  },

  -- The hour of the evening: when it has rung, on setting out and what each village adds to it, at the
  -- table, when they dance, and when the lamp has run out.
  hours = { rung = 17.4, out = 17.5, village = .13, table = 18.7, dance = 19.2, late = .5 },

  notes = {
    go = "feast.notes.go", out = "feast.notes.out", all = "feast.notes.all",
    off = "feast.notes.off", table = "feast.notes.table", post = "feast.notes.post", back = "feast.notes.back"
  },
  hints = {
    nobody = "feast.hints.nobody",
    ready = "feast.hints.ready",
    go = "feast.hints.go",
    all = "feast.hints.all",
    off = "feast.hints.off",
    fetch = "feast.hints.fetch",
    table = "feast.hints.table",
    back = "feast.hints.back"
  },

  -- The evening: { ID, WHO, text or a function of the state, row, only when }. The row leads to the
  -- next one. What is seen goes by the ids: the cues in modules/guests.lua.
  evening = {
    { "come", HM, "feast.evening.come", "feast.evening.come.row" },
    { "ashore", HM, "feast.evening.ashore", "feast.evening.ashore.row" },
    { "wife", WIFE, "feast.evening.wife", "feast.evening.wife.row" },
    { "chair", INGRID, "feast.evening.chair", "feast.evening.chair.row" },
    { "cushion", RAGNA, "feast.evening.cushion", "feast.evening.cushion.row" },
    { "fish", VICAR, "feast.evening.fish", "feast.evening.fish.row" },
    { "cod", INGRID, function(s)
      return broke(s, "exhibition") and "feast.evening.cod"
        or "feast.evening.cod_2"
    end, "feast.evening.cod.row" },
    { "honest", INGRID, "feast.evening.honest",
      "feast.evening.honest.row", function(s) return told(s, "truth") end },
    { "serve", COOK, function(s)
      return broke(s, "soup") and "feast.evening.serve"
        or "feast.evening.serve_2"
    end, "feast.evening.serve.row" },
    { "tore", TORE, "silence", "silence" },
    { "tastes", TORE, "feast.evening.tastes", "silence" },
    { "does", COOK, "feast.evening.does", "silence" },
    { "more", COOK, "feast.evening.more", "feast.evening.more.row" },
    { "cake", AGDA, function(s)
      return broke(s, "cake") and "feast.evening.cake"
        or "feast.evening.cake_2"
    end, "feast.evening.cake.row", function(s) return s.done.cake end },
    { "count", RAGNA, "feast.evening.count", "feast.evening.count.row" },
    { "seen", AGDA, "feast.evening.seen", "feast.evening.seen.row" },
    { "rowing", TORE, "feast.evening.rowing", "feast.evening.rowing.row" },
    { "tar", HALVARD, function(s)
      return told(s, "lie") and "feast.evening.tar"
        or "feast.evening.tar_2"
    end, "feast.evening.tar.row" },
    { "back", HALVARD, "feast.evening.back", "feast.evening.back.row" },
    { "name", HALVARD, "feast.evening.name", "silence" },
    { "bowl", COOK, "feast.evening.bowl", "feast.evening.bowl.row" },
    { "shoes", INGRID, "feast.evening.shoes", "feast.evening.shoes.row" },
    { "lamps", RAGNA, "feast.evening.lamps", "silence" },
    { "eats", HALVARD, "silence", "silence" },
    { "good", HALVARD, "feast.evening.good", "silence" },
    { "true", COOK, "silence", "feast.evening.true.row" },
    { "music", VICAR, "feast.evening.music", "feast.evening.music.row" },
    { "dance", RAGNA, "feast.evening.dance", "feast.evening.dance.row" },
    { "whatback", HALVARD, "feast.evening.whatback", "feast.evening.whatback.row" },
    { "pip", AGDA, "feast.evening.pip", "feast.evening.pip.row" },
    { "silent", "who.pip", "silence", "silence" },
    { "light", WIFE, "feast.evening.light", "feast.evening.light.row" },
    { "nowhere", HM, "feast.evening.nowhere", "feast.evening.nowhere.row" },
    { "sign", HM, "feast.evening.sign", "feast.evening.sign.row" },
    { "warmly", HM, "feast.evening.warmly", "silence" },
    { "himself", POSTMAN, "feast.evening.himself", "silence" },
    { "letter", HM, "feast.evening.letter", "silence" },
    { "all", POSTMAN, "feast.evening.all", "silence" },
    { "sit", WIFE, "feast.evening.sit", "silence" },
    { "rest", HM, "feast.evening.rest" },
    { "late", AGDA, "feast.evening.late", "letters.havnholmen.twice.row" },
    { "morning", HM, "feast.evening.morning", "feast.evening.morning.row" },
    { "chairs", WIFE, "feast.evening.chairs", "feast.evening.chairs.row", function(s) return not s.waiting end },
    { "parcel", WIFE, "feast.evening.parcel", "feast.evening.chairs.row", function(s) return s.waiting end }
  },
  -- Afterwards. The first time that one offers to help, and the note where nobody lives.
  rather = "feast.rather",
  what = "letters.grytholmen.good.row",
  gone = "feast.gone",
  -- Next year's invitations. Each list has one text for each time that they go round, and begins again.
  post = {
    mind = "feast.post.mind", take = "letters.rod.meant.row", row = "letters.labels.read", back = "feast.post.back",
    ask = {
      "feast.post.ask.1",
      "feast.post.ask.2" },
    given = {
      "feast.post.given.1",
      "feast.post.given.2" },
    SALTVIKA = {
      "feast.post.saltvika.1",
      "feast.post.saltvika.2",
      "feast.post.saltvika.3" },
    HAVNHOLMEN = {
      "feast.post.havnholmen.1",
      "feast.post.havnholmen.2",
      "feast.post.havnholmen.3" },
    KIRKEVIK = {
      "feast.post.kirkevik.1",
      "feast.post.kirkevik.2",
      "feast.post.kirkevik.3" },
    ["NORDVÅG"] = {
      "feast.post.nordvag.1",
      "feast.post.nordvag.2",
      "feast.post.nordvag.3" },
    GRYTHOLMEN = {
      "feast.post.grytholmen.1",
      "feast.post.grytholmen.2",
      "feast.post.grytholmen.3" },
    ["SKJÆRVIK"] = {
      "feast.post.skjaervik.1",
      "feast.post.skjaervik.2",
      "feast.post.skjaervik.3" },
    ["FISKEVÆR"] = {
      "feast.post.fiskevaer.1",
      "feast.post.fiskevaer.2",
      "feast.post.fiskevaer.3" },
    postman = {
      "feast.post.postman.1",
      "feast.post.postman.2",
      "feast.post.postman.3" },
    thanks = {
      "feast.post.thanks.1",
      "feast.post.thanks.2",
      "feast.post.thanks.3" }
  },
  -- While the lamp burns.
  stay = "feast.stay",
  leave = "feast.leave",
  staying = {
    { RAGNA, "feast.staying.1" },
    { TORE, "feast.staying.2" },
    { WIFE, "feast.staying.3" },
    { COOK, "feast.staying.4" },
    { VICAR, "feast.staying.5" },
    { POSTMAN, "feast.staying.6" },
    { INGRID, "feast.staying.7" }
  }
}
