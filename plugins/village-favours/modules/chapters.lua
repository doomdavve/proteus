-- The words of the long story, which modules/tale.lua tells: docs/LOFOTEN_STORY.md, chapter 6.
-- Texts have at most 160 characters, labels 23 and the radio's words 64. Nobody ever says who did
-- it, and what everybody has on their conscience is only touched: it was a pity.
--
-- A SCENE is { text, rows, who, pip }: ROWS are the answers, or the ordinary menu; WHO is somebody
-- else there than the one who usually speaks; PIP is said on the boat's radio.
local GOODBYE = { id = "bye", label = "GOODBYE" }
local OFFER = { { id = "tale_yes", label = "I WILL SHOW IT" }, { id = "tale_no", label = "NOT TODAY" }, GOODBYE }

return {
  -- What the player may bring up, by the name that tale.lua has for it.
  labels = {
    paper = "IS THAT A NEWSPAPER?",
    show = "LOOK AT THIS PICTURE",
    tell = "THEY WERE NEVER ASKED",
    letter = "DID YOU GET A LETTER?",
    jar = "ABOUT THAT HERRING...",
    back = "WHO IS IT TO?",
    postman = "I HAVE A LETTER HERE"
  },

  -- The notebook, by step.
  notes = {
    show = "SHOW THE PICTURE",
    shown = "HAVE SEEN THE PICTURE", -- And how many.
    tell = "TELL THEM IN GJESTEHAVN",
    ask = "ASK ABOUT A LETTER",
    jar = "THE HERRING FROM 1996",
    letter = "A LETTER",
    hole = "A LETTER, WITH A HOLE"
  },

  scenes = {
    -- The cod came whole, or it did not.
    paper = { "There is a corner of newspaper sticking out of the cod. I pulled. 1974! And a photograph. Everybody is in it. Would you show it to people? Only show it.", OFFER },
    paper_broken = { "The cod is full of newspaper. 1974! I have read all of it. There is a photograph, and everybody is in it. Would you show it to people? Only show it.", OFFER },
    yes = { "Seven villages. Any order will do. Only show it. If somebody asks how I am, say that I looked busy.",
      { { id = "bye", label = "I AM ON MY WAY" } } },
    no = { "No hurry. It has been inside a cod. It is used to waiting." },
    tell = { "But I asked them! I wrote! Seven letters, seven stamps. I gave them to the postman myself. Somebody must have got one. Would you ask them about a letter?",
      { { id = "tale_wife", label = "AND THEN?" }, GOODBYE } },
    wife = { "Then he bought a towel, and stood on the longest jetty all day. Well? I said. He said that it was early yet.", nil, "HIS WIFE" },
    tore = { { id = "tale_tore", label = "DID YOU READ IT?" }, GOODBYE },
    jar = { "That one? Here it is, in its jar. One moment, I weigh it. ...From habit. It has not lost a gram, and it has been farther than I have. Shall I open it?",
      { { id = "tale_open", label = "OPEN IT, PLEASE" }, GOODBYE } },
    open = { "It is a letter! It says: The party is on again. Same place. Bring your chairs.",
      { { id = "tale_back", label = "WHO IS IT TO?" }, GOODBYE } },
    back = { "TORE, SALTVIKA. So it did reach him, and he sent it back. On principle. There is a small round hole in the corner. Nobody here can think what it is from.",
      { GOODBYE }, nil, "Why would a fish need a stamp?" }, -- A short menu does not cover the radio's words.
    postman = { "Ah. Has there been any answer?",
      { { id = "tale_answer", label = "NO. NONE AT ALL." }, GOODBYE } },
    answer = { "No. No, I see. ...It was such a lovely spring, and I only went out for an hour. Let me sit here for a while. I must think of how to say this." }
  },

  -- Seven villages see the picture: first a long look, and then, asked what it was like, the rest.
  look_on = "WHAT WAS IT LIKE?",
  looks = {
    SALTVIKA = { "Where did you get that? ...That is me, with hair. And that is my brother, beside me. Look at him. He is laughing.",
      "It was a good evening. A pity that I said something. The summer after, Gjestehavn had its flags out again. We saw it from here. Nobody had asked us." },
    HAVNHOLMEN = { "Wait, I must hold it under the lamp. ...There it is! On the table, in the middle. The lamp, I mean. I am the one looking at it.",
      "What an evening. It was a pity about the lamp. No, I say no more about the lamp. They never asked us again, so I suppose that they know." },
    KIRKEVIK = { "Let me find my glasses. ...I have them on. In the picture too. And there is the organ! Look how dry it is.",
      "A blessed evening. A pity about the... about blessings. We were not asked again. One understands it completely." },
    ["NORDVÅG"] = { "Look at us! That is me, with my arms out. I am showing them how long it was. The two beside me have had to move.",
      "I have never had such an evening. A pity about the way home. And then they never asked us again. I know why. You need not say it." },
    GRYTHOLMEN = { "Everybody has a bowl. Look! Everybody. And there is a queue. ...Can I hold it a little longer?",
      "Nobody has been so happy since. It was a pity about the soup. No, it was good! That was the pity. They never asked us again." },
    ["SKJÆRVIK"] = { "Hm. ...Hm. That is me. I am not old there either.",
      "It was a good evening. I have to say so. It is a pity that I remember all of it. I was not asked again. I did not ask why." },
    ["FISKEVÆR"] = { "Eleven doors. One lamp. Nobody is standing. ...I only count. Do not take it away yet, I have not finished.",
      "A good evening. It is in the book. It is a pity about one of the lines. The year after, they had a party without us. That is in the book too." }
  },
  -- He is in it. He does not say so.
  rod_look = "That is a good chair, the one at the end of the table. I know a man who sat in it. He hardly dared to.",

  -- Said once, on the first call at that step.
  greetings = {
    paper = { GJESTEHAVN = "There you are! Look at the cod. No, closer. There is something in it, and it is not cod." },
    show = { GJESTEHAVN = "How many have seen it? No, do not tell me. ...How many?" },
    tell = { GJESTEHAVN = "All seven? And what did they say? You may sit down first. I would rather stand." },
    ask = { GJESTEHAVN = "Has anybody had a letter? They were good letters. I used a ruler." },
    letter = {
      GJESTEHAVN = "What have you there? That is my handwriting! ...Why does it smell of herring?",
      SALTVIKA = "They say that it was to me. An invitation. And I sent it back. On principle. It was a good principle.",
      ["FISKEVÆR"] = "The whole quay has talked about the handwriting. Whoever wrote it used a ruler." }
  },

  -- What Pip says on the way in.
  pip = {
    tell = { GJESTEHAVN = "He is on the jetty. I think he has been there since we left." },
    jar = { ["FISKEVÆR"] = "Ask her about the herring. Not about the price." },
    letter = { SILDVIK = "He is fishing. He looks very happy." }
  },

  -- WHERE SHOULD I GO? with this in hand, where naming a village is not enough. GO is "Go north. Not
  -- far.", and WIND only the bearing.
  hints = {
    paper = function(go) return "They say that the harbour master in Gjestehavn has found something in the cod, and wants to show it to you. " .. go end,
    tell = function(go) return "He is waiting in Gjestehavn. He has been told that he does not look like it. " .. go end,
    jar = function(go) return "That herring? Ragna has it, in Fiskevær. " .. go end,
    -- As if it were the weather.
    letter = function(go, wind) return "I cannot help you there. A fine day, though. The herring is in, and the postman lives up in Sildvik, " .. wind .. " of here. He will be out in it." end
  }
}
