-- The words of the second party, which modules/party.lua tells: docs/LOFOTEN_STORY.md, chapter 8.
-- The limits are those of modules/chapters.lua. What happens between two sentences is seen, not
-- told; "..." is somebody who says nothing. Pip is not on the radio at the table, and nobody says why.
local HM, WIFE, INGRID, RAGNA = "THE HARBOUR MASTER", "HIS WIFE", "BIG INGRID", "RAGNA, FISH BUYER"
local VICAR, COOK, TORE = "THE VICAR", "THE COOK", "TORE, FISHERMAN"
local AGDA, HALVARD, POSTMAN = "AGDA, LIGHTHOUSE KEEPER", "OLD HALVARD", "THE POSTMAN"

local function told(s, what) return s.told and s.told.cod == what end
local function broke(s, what) return s.broke and s.broke[what] end

return {
  -- In Grytholmen, when everybody is ready, and in Gjestehavn, when it has rung: { text or a
  -- function of the state, row, who, pip }. The row leads to the next one.
  ring = "EVERYBODY IS READY",
  ringing = {
    { "Ready? What for? ...Everybody? And what do they say?", "NOBODY WILL GO FIRST" },
    { function(s)
      return "Then somebody ought to ring a bell. ...Yes. I know. "
        .. (s.done.bell and "I have a bell. It is full of soup." or "I have a pot and a ladle. I have thought of it before.")
    end, "THEN RING IT" },
    { "It has to be evening first. One does not ring for dinner at half past four. ...Is it evening?", "IT IS NOW" },
    { "THERE! ...It is flat. It has been flat since the party. How far do you think that one could hear it?", "ALL THE WAY",
      nil, "That was flat. I felt it in the antenna." },
    { "They are out on the quays, then. All of them. ...And now nobody knows what one does. He has a boat for that, in Gjestehavn." }
  },
  go = "DID YOU HEAR IT?",
  going = {
    { "It rang! It is flat. It is the finest thing that I have heard since 1974.", "ARE YOU COMING?" },
    { "I? No. I cannot come. I have guests to receive. ...There is something on my shoe.", "THEN I WILL FETCH THEM" },
    { function(s)
      return (s.job and "Put that down here, it can wait for a day. " or "")
        .. "It is what I bought her for. I never got farther than the end of the jetty. ...Wait. I will start the engine for you."
    end, "YOUR WIFE HAS A COAT ON" },
    { "...", "WELL?", WIFE },
    { "She threw me the rope! ...I have never held this end of it.", "CASTING OFF", nil, "She is aboard. She did not ask. I like her." }
  },

  -- The villages: { what they say, row, what they answer when she has said it, row, Pip }.
  well = "Well?",
  pause = "...",
  fetch = {
    SALTVIKA = { "It rang! So we stood up, all of us, with our chairs. ...And then nobody knew which way one walks.", "TO THE BOAT, I THINK",
      function(s)
        return "I have brought coffee. It is from Tuesday. "
          .. (s.done.cow and "The others take my boats. They are not with you. They are only out for a sail."
            or "And Rosa. She likes to look forward. The others are only out for a sail.")
      end, "THERE IS ROOM FOR YOU", "There are boats behind us. They are looking the other way." },
    HAVNHOLMEN = { "I have taken the lamp down. It has never been down before. ...Does one just step over the edge?", "ONE DOES",
      function(s) return "There IS a step! ...I sit here, with the lamp in my lap." .. (s.done.cow and " Rosa goes in front. She likes to look forward." or "") end,
      "MIND THE STEP", "I can see much better now. We have a lighthouse." },
    KIRKEVIK = { "We came out at the first stroke. We have each a chair and a hymn book. Nobody has begun to sing. That is how serious it is.", "THERE IS ROOM",
      function(s)
        return s.done.piano and "I had better come with the piano. I would not like to leave it alone. ...You will keep both hands on the wheel?"
          or "There is a piano there already? Then I come as I am. ...You will keep both hands on the wheel?"
      end, "BOTH HANDS" },
    ["NORDVÅG"] = { "We have our good shoes on! We have the chair! What are we waiting for? ...No. Really. What does one wait for?", "FOR US, I THINK",
      "HA! Well! Into the boats, all of you! ...I take my own. If I sat down in yours, the rest of you would see nothing but sky.", "FOLLOW US",
      "She took her own boat. Ours is grateful." },
    GRYTHOLMEN = { "I rang it, and then I stood here. I am holding the pot, so that it does not get cold. ...Is it far?", "NOT VERY",
      "I sit here, with both arms round it. It is hot. Somebody has lent me mittens. ...Seven.", "HOLD ON TO IT" },
    ["SKJÆRVIK"] = { "Hm. I heard it. It is flat.", "THERE IS SOUP",
      "I will come. By myself. Later, and a good way behind. ...These others can go now. They are only standing here because I am.", "WE WILL KEEP A CHAIR",
      "He said that he will come. So he will come." },
    ["FISKEVÆR"] = { "I have counted us. We are all here. Nobody has left. That has been the trouble the whole time.", "COUNT AGAIN",
      "One boat has left. ...I am not following you. It is the same direction, that is all. I have written it down as fishing.", "GOOD FISHING",
      "She is following us. I have written it down as following." }
  },
  -- Pip, when the pot is aboard, or the piano; and when both are.
  tide = { "We lie a little low in the water. It is the tide.", "That is a great deal of tide." },
  -- What she says of it, after so many villages.
  islands = { [3] = "He told me that they were all much alike. ...He had not seen them either.",
    [7] = "That was all of them. ...They are quite close together." },
  sail_on = "ON WE GO",
  wife = "HIS WIFE",

  -- Somewhere that has been fetched. She is the only one who can answer.
  seen = { "I have seen this one.", "They have left the door open. ...So did I, I think." },
  not_yet = "Not yet. I come a good way behind. You have to leave, for that.", -- Halvard.
  race = "So many boats! Is it a race? ...Who is winning?", -- Anybody else.
  only_looking = "So many boats. ...No, no. Do not wait for me. I am only looking.", -- The postman.
  tables = "There are eleven doors on the jetty, and not one chair. ...They bring their own. I wrote it myself.",
  notes_on_doors = { "A NOTE ON THE DOOR", "Gone to a party.", SILDVIK = "Gone to say something." },
  leave_note = "LEAVE IT THERE",
  -- She waits, and everybody goes home again for a while.
  resumes = "There you are. ...Well? They have found what they forgot. It was a hat.",
  waits = "Then I wait here. I am good at it. ...And the others have forgotten something at home, all of them. They always do.",

  pip = {
    ring = { GRYTHOLMEN = "He has put the ladle down. He is looking at it." },
    go = { GJESTEHAVN = "He is out on the jetty. He has combed his moustache." },
    out = {
      SALTVIKA = "They all have a chair. Nobody is sitting down.",
      HAVNHOLMEN = "The lighthouse is dark. She is carrying something.",
      KIRKEVIK = "That is the whole congregation. And no gulls.",
      ["NORDVÅG"] = "Ingrid is on the quay. The quay is holding.",
      GRYTHOLMEN = "He is holding on to the pot. Or the other way round.",
      ["SKJÆRVIK"] = "Halvard is not going anywhere. He has washed for it.",
      ["FISKEVÆR"] = "Ragna is counting them. Nobody moves, so it is easy.",
      GJESTEHAVN = "He is sweeping the jetty. It is very clean." },
    fetched = "We have been here. There was somebody then.",
    behind = "Halvard is standing by his boat. He is not looking at us.",
    all = "There are lamps on the jetty. I will be quiet now.",
    table = "The lamps are still burning. We still have a chair.",
    mind = "He has seven letters in his hand. He is looking at us.",
    post = "We have post for them. Sit up straight, skipper.",
    back = "He is on the jetty. He is pretending to count the boats.",
    empty = "Nobody is at home. They have left the light on."
  },

  -- The hour of the evening: when it has rung, on setting out and what each village adds to it, at the
  -- table, when they dance, and when the lamp has run out.
  hours = { rung = 17.4, out = 17.5, village = .13, table = 18.7, dance = 19.2, late = .5 },

  notes = {
    go = "IT RANG. GJESTEHAVN.", out = "VILLAGES TO FETCH", all = "ALL ABOARD. GJESTEHAVN.",
    off = "PLAN B IS WAITING", table = "THE PARTY", post = "NEXT YEAR'S LETTERS", back = "BACK TO GJESTEHAVN"
  },
  hints = {
    nobody = function() return "The chairs are out, and we all have boats. It is only that nobody likes to go first. Somebody ought to ring a bell." end,
    ready = function(go) return "The cook in Grytholmen can be heard a long way off, if he wants to. Somebody ought to tell him that we are ready. " .. go end,
    go = function(go) return "It rang, and we all came out. We do not know what comes next. There is a boat in Gjestehavn that was bought for it. " .. go end,
    all = function(go) return "Home, then. ...I said home. " .. go end,
    off = function() return "PLAN B? She is waiting for you, with somebody aboard who is good at it. Ask for your big boat in any village." end,
    table = function(go) return "They are all in Gjestehavn. One can hear it from here, when the wind is right. " .. go end,
    back = function(go) return "All seven have had theirs. He will want to hear it. He stands on the jetty, and pretends that he does not. " .. go end
  },

  -- The evening: { ID, WHO, text or a function of the state, row, only when }. The row leads to the
  -- next one. What is seen goes by the ids: the cues in modules/guests.lua.
  evening = {
    { "come", HM, "One boat. ...Two. ...Three. I will stop counting. It was supposed to be a joke, all those jetties. ...Is that EVERYBODY?", "NEARLY" },
    { "ashore", HM, "I had a speech. It was mostly about an organ. ...Come in! Sit down! There are eleven doors, and no chairs at all!", "THEY BROUGHT THEM" },
    { "wife", WIFE, "Well.", "WELL." },
    { "chair", INGRID, "Ragna! Here is your chair! I have looked after it since 1974. Nobody has sat in it. Nobody COULD.", "IT IS SMALL, AND PINK" },
    { "cushion", RAGNA, "It is not mine. Thank you. ...Vicar, here is yours. It is four hundred grams lighter than when I got it. I have brought a cushion.", "HOW KIND" },
    { "fish", VICAR, "There is a fish on it. ...One does not ask a chair where it has been.", "SIT DOWN, EVERYBODY" },
    { "cod", INGRID, function(s)
      return broke(s, "exhibition") and "Here is the cod! The front is here, and the back is there, and the bread goes in between! Nobody is to take care of it. Do you hear? NOBODY."
        or "Here is the cod! Knock on it! PLASTER! ...The ends are cod. And nobody is to take care of it. Do you hear? NOBODY."
    end, "WE HEAR" },
    { "honest", INGRID, "And that one there told me that it was plaster. ME! On my own quay! Give that one a big spoon!",
      "THANK YOU", function(s) return told(s, "truth") end },
    { "serve", COOK, function(s)
      return broke(s, "soup") and "It is only soup. It is hot. I have heard that it is not always hot when it gets there. ...Hold out your bowls."
        or "It is only soup. There is enough. There has been enough for a long time. ...Hold out your bowls."
    end, "HERE IS MINE" },
    { "tore", TORE, "...", "..." },
    { "tastes", TORE, "It tastes of cod.", "..." },
    { "does", COOK, "Yes. It does.", "..." },
    { "more", COOK, "There is more.", "YES, PLEASE" },
    { "cake", AGDA, function(s)
      return broke(s, "cake") and "And afterwards there is cake. It is only the one floor, but it is modern."
        or "And afterwards there is cake. I have got down to the second floor."
    end, "AFTERWARDS", function(s) return s.done.cake end },
    { "count", RAGNA, "There are two chairs too many. I have counted them twice. ...There is a name on one of them.", "HE IS COMING LATER" },
    { "seen", AGDA, "There is somebody out there. I would have waved the lamp, but it is on the table. ...He does not need it. He never looks up.", "IS HE ROWING?" },
    { "rowing", TORE, "It is Halvard! All that way! He could have had a tow!", "HE IS NOT WITH US" },
    { "tar", HALVARD, function(s)
      return told(s, "lie") and "I have brought tar. And two photographs of a cod, framed. Somebody said that I admire them. ...I have got used to the frames."
        or "I have brought tar."
    end, "YOU ROWED ALL THE WAY?" },
    { "back", HALVARD, "It is water all the way. I am not even... Hm. My back.", "SIT DOWN" },
    { "name", HALVARD, "There is a name on this chair. ...It is mine. It is spelled right.", "..." },
    { "bowl", COOK, "There is soup. One does not have to. ...One does not have to say anything, either.", "NOBODY IS LOOKING" },
    { "shoes", INGRID, "I am looking at my shoes. They are VERY good shoes.", "AND RAGNA?" },
    { "lamps", RAGNA, "I am counting the lamps. There are ten. ...There are still ten.", "..." },
    { "eats", HALVARD, "...", "..." },
    { "good", HALVARD, "Good.", "..." },
    { "true", COOK, "...", "IT MUST BE TRUE" },
    { "music", VICAR, "I think that somebody ought to play something. It is only a piano. ...I shall keep both feet on the jetty.", "PLAY!" },
    { "dance", RAGNA, "Halvard is dancing. ...He is very good. I have no column for that.", "HOW IS YOUR BACK?" },
    { "whatback", HALVARD, "What back?", "NOTHING. DANCE!" },
    { "pip", AGDA, "And you, little one? You have not touched your soup. Is there anything that you need?", "PIP?" },
    { "silent", "PIP", "...", "..." },
    { "light", WIFE, "There is a light out there. A small one. It is coming in from the open sea.", "WHO IS MISSING?" },
    { "nowhere", HM, "There is nowhere to tie up! There is a boat at every jetty, and another outside that! ...I have waited so long for this. Hold my towel.", "YOUR LANTERN" },
    { "sign", HM, "AHOY! CAN YOU READ THE SIGN?", "IT SAYS NO MOORING" },
    { "warmly", HM, "BUT WARMLY! COME IN! COME IN!", "..." },
    { "himself", POSTMAN, "Nobody has asked me. I only thought that I should come, and say it myself.", "..." },
    { "letter", HM, "Did you get my letter?", "..." },
    { "all", POSTMAN, "I got all of them.", "..." },
    { "sit", WIFE, "Sit down. This is your chair. I have put it out every summer. ...In case.", "..." },
    { "rest", HM, "The lamp is still burning. Nobody has to go home yet." },
    { "late", AGDA, "The lamp has run out. ...There. Good night, everybody. Once.", "GOOD NIGHT, AGDA" },
    { "morning", HM, "They shook hands, and promised to do it again next year. And then they went home. ...Every one of them in the wrong boat.", "AND THE CHAIRS?" },
    { "chairs", WIFE, "The wrong chairs, too. ...They will have to come back with them.", "GOOD MORNING", function(s) return not s.waiting end },
    { "parcel", WIFE, "The wrong chairs, too. ...That parcel of yours is still here. It has had a quiet night.", "GOOD MORNING", function(s) return s.waiting end }
  },
  -- Afterwards. The first time that one offers to help, and the note where nobody lives.
  rather = "We could do it ourselves now. We have thought about it, and we would rather that you came.",
  what = "WHAT IS IT?",
  gone = "Gone to dinner. If you are the postman, so are you.",
  -- Next year's invitations. Each list has one text for each time that they go round, and begins again.
  post = {
    mind = "WHAT HAVE YOU THERE?", take = "I WILL TAKE THEM", row = "A LETTER FOR YOU", back = "ALL SEVEN DELIVERED",
    ask = {
      "These? Next year's invitations. It is a little early. ...Would you mind taking them? The postman offered. But he went so pale.",
      "It is time for the invitations again. They have all said yes already. ...But one ought to be asked. Would you mind?" },
    given = {
      "Seven. The stamps are straight. I have written the same thing as the last time. ...It worked.",
      "Seven. It says: Bring your chairs. It does not say whose. They will know." },
    SALTVIKA = {
      "To me? And it is DRY! ...I do not know how one opens a dry one. I shall ask my brother.",
      "From Gjestehavn! I have asked the fish to wait. They may hear it afterwards.",
      "I read them aloud now, out here. The herring listen as if they had been invited." },
    HAVNHOLMEN = {
      "A letter, and I did not even write it! ...Open it? No, no. I shall sit with it for a while first.",
      "We are invited! I shall put it in the lamp. Then it goes round.",
      "I know what it says. I want to read it all the same. The light goes round for the same reason." },
    KIRKEVIK = {
      "An answer! ...No. A question. It is even better. I shall read it out on Sunday, instead of the end.",
      "Bring your chairs, it says. I have stopped looking for mine. I bring the one that I have.",
      "I read the last one out in church. They all said: Yes, please. It is not in the hymn book, but it ought to be." },
    ["NORDVÅG"] = {
      "A LETTER! Quiet, everybody! ...It says that I am to come. ME! Somebody fetch a frame!",
      "The wall is full of letters. I have had to take down a window!",
      "I KNOW that we are going! Give it here all the same! I want to be ASKED!" },
    GRYTHOLMEN = {
      "Wait. I have to wash my hands. ...It does not say a word about soup. That means that I am to bring it.",
      "It does not smell of herring. I had got used to that.",
      "He asks how many bowls. I always answer: One more." },
    ["SKJÆRVIK"] = {
      "Hm. A letter. ...It says that I am welcome. It is spelled right. I have looked twice.",
      "Hm. Again. ...One was enough. I do not mind two.",
      "I have kept the others. I will not say where. You have not asked." },
    ["FISKEVÆR"] = {
      "Eight grams. The last one was nine. That was the herring. ...I shall enter it under: letters.",
      "I have a page for letters now. There is nothing to add up on it. It is my best page.",
      "Eight grams, again. A reliable man. I shall write that in the margin." },
    postman = {
      "Is that... seven letters? No, no. You take them. I only want to hold the bag for a moment. ...There. That is what it weighs.",
      "Seven, again. I can feel it from here. ...You have not been fishing on the way? No. I had to ask.",
      "I offered, this year too. I got as far as the door. That is farther than the last time." },
    thanks = {
      "All seven? Already? And nobody has said no? ...There is a whole year to go. I had better start sweeping. Thank you.",
      "All seven. Thank you. ...The first time, I waited by the window every day. Now I only do it because the view is good.",
      "That was all of them, then, and no herring. Thank you. ...The same again next year? I like to say that. The same again." }
  },
  -- While the lamp burns.
  stay = "I WILL STAY A LITTLE",
  leave = "IT IS GETTING LATE",
  staying = {
    { RAGNA, "Halvard has had eight bowls. In 1974 it was seven. ...I only write it down." },
    { TORE, "My brother and I have talked. He said that the coffee was from Tuesday. I said yes. It was a long talk." },
    { WIFE, "Seven islands, and home before dark. ...Next time I would like to go ashore." },
    { COOK, "Whose mittens are these? ...Nobody knows. I keep them on. There is one over, if anybody is cold." },
    { VICAR, "I have felt underneath the piano. It is dry. I have felt twice." },
    { POSTMAN, "They have given me three letters to take home. I have put them in my cap. I sit very straight." },
    { INGRID, "Look at him! He dances like a much younger cod!" }
  }
}
