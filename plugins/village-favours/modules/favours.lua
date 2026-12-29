-- What people ask. A favour in STORIES is asked once, and only in a world that has its villages.
--   Carry:  to, aboard; warm = seconds until it is cold, or gentle = true for no leaps.
--   Ask:    to, note, question, answers: what the player reports decides who is pleased.
--   Rounds: rounds = how many other villages to call at, and then home again. HOW says so once
--           it is accepted: any village will do.
-- AFTER, SPOILED_AFTER: what they say of it the next time we call, by village. PIP is the radio's
-- remark on arriving with it, at most 64 characters. SINCE another STORY has been told, these take
-- the place of its other words. NEVER_AFTER is one after which nobody asks for it any more.
-- BIG ones need the bigger boat, and are asked only of somebody who has come in her.
-- NEVER is a village that has nothing to do with it, neither as the one that asks nor as the other.
-- Labels have at most 23 characters, and texts 160.
return {
  stories = {
    { id = "lunch", from = "SALTVIKA", to = "GRYTHOLMEN", aboard = "LUNCH FOR GRYTHOLMEN",
      ask = "My brother is the cook in Grytholmen. Take him this lunch. He has soup, but he will not say what is in it.",
      row = "HERE IS YOUR LUNCH",
      done = "He sent lunch. To a cook. ...It is good. Do not tell him I said that. Tell him I said Hm.",
      pip = "Grytholmen. Lunch is served. By us.",
      after = { SALTVIKA = "He said Hm? About my lunch? ...That is the nicest thing he has said since 1988.",
        GRYTHOLMEN = "It is you, with the lunch! I have looked inside the sandwich. I still have questions." } },

    { id = "soup", from = "GRYTHOLMEN", to = "SKJÆRVIK", aboard = "HOT SOUP FOR SKJÆRVIK", warm = 300,
      ask = "Old Halvard in Skjærvik never takes soup, and will not say why. Bring him some. Quickly, while it is hot!",
      row = "SOUP, STILL HOT",
      done = "Hm. ...Hm! Tell them it was acceptable. No. Tell them nothing. Is there more?",
      spoiled_row = "SOUP, NO LONGER HOT",
      spoiled = "Cold. Good. Hot soup is showing off. Tell them it was cold. It was.",
      pip = "Skjærvik. Try to look warm.",
      after = { GRYTHOLMEN = "He wanted more? He said nothing? That is a yes. I shall frame the pot.",
        ["SKJÆRVIK"] = "Hm. You. ...You have not got any soup with you? No. I can see that. I looked." },
      spoiled_after = { GRYTHOLMEN = "Cold?! We do not speak of it. We speak of it a little. Cold!",
        ["SKJÆRVIK"] = "Hm. The cold one. I finished it. Out of spite." },
      since = { story = "cook",
        ask = "Halvard. In Skjærvik. He will not ask for soup, and I dare not offer it. Take him this. Quickly, while it is hot! Do not say anything." } },

    { id = "cod", from = "NORDVÅG", to = "SKJÆRVIK", never_after = "laugh", note = "ASK SKJÆRVIK ABOUT COD",
      ask = "They talk about my cod in Skjærvik. Find out what they say. I will not be angry. I will only remember it.",
      row = "WHAT ABOUT THE COD?",
      question = "The cod? Plaster. I know plaster. My cousin made it. Now you will go and tell her, I suppose.",
      back = "ABOUT THE COD...",
      pip = "Skjærvik. Ask about the cod. Casually.",
      report = "Well? What do they say in Skjærvik?",
      answers = {
        { id = "truth", label = "THEY SAY IT IS PLASTER",
          says = "Plaster! ...It is plaster in the middle. The ends are cod. You are honest. I do not like it, but I respect it.",
          regard = { ["NORDVÅG"] = 1, ["SKJÆRVIK"] = 2 },
          after = { ["NORDVÅG"] = "Here is the honest one. I have put up a sign. COD, IT SAYS. PARTLY.",
            ["SKJÆRVIK"] = "You told her. Hm! And you still have both ears. Good." } },
        { id = "lie", label = "THEY ADMIRE IT",
          says = "I knew it! I shall send him a photograph. Framed. Two photographs!",
          regard = { ["NORDVÅG"] = 3 },
          after = { ["NORDVÅG"] = "I sent him the photographs. He has not answered. He must be moved.",
            ["SKJÆRVIK"] = "She sent me a photograph. Of a cod. Framed. TWO. What did you say to her?" } } },
      since = { story = "laugh", -- With the question still on its way.
        report = "Skjærvik? I know what they say there. Say it anyway! Go on!",
        answers = {
          { id = "truth", label = "THEY SAY IT IS PLASTER",
            says = "PLASTER! Ha! And we threw him in for it! ...I ought to send him a towel.",
            regard = { ["NORDVÅG"] = 1, ["SKJÆRVIK"] = 2 },
            after = { ["SKJÆRVIK"] = "She has sent me a towel. It is dry. That is new." } },
          { id = "lie", label = "THEY ADMIRE IT",
            says = "They do NOT! ...You are a terrible liar. I like it. I shall send him two photographs. Framed.",
            regard = { ["NORDVÅG"] = 1 },
            after = { ["SKJÆRVIK"] = "She has sent me two photographs of a cod. On the back it says: Ha. Both of them." } } } } },

    { id = "tar", from = "SKJÆRVIK", to = "KIRKEVIK", aboard = "TAR FOR KIRKEVIK",
      ask = "The church in Kirkevik wants tar. It does not know that yet. Give it to the vicar.",
      row = "TAR, FROM SKJÆRVIK",
      done = "Tar. He sends it every year. We thank him, and paint the church white. Then he sails past and says Hm.",
      pip = "Kirkevik. I smell of tar. I have no nose, and still.",
      after = { ["SKJÆRVIK"] = "Hm. I sailed past the church. White. Again. Next year I send two.",
        KIRKEVIK = "We used the tar! On the boat. Under the boat. He must never look under the boat." } },

    { id = "cake", from = "KIRKEVIK", to = "HAVNHOLMEN", aboard = "WEDDING CAKE", gentle = true,
      ask = "A wedding cake, for Havnholmen! Four floors. Do not jump the waves. Drive as if it were a cake.",
      row = "ONE WEDDING CAKE",
      done = "Four floors! And the little couple still standing. That is more than I expected of either of them.",
      pip = "Havnholmen. Slowly. The little couple is watching.",
      after = { KIRKEVIK = "All four floors! I married them. I was looking at the cake.",
        HAVNHOLMEN = "The wedding was lovely. There is cake left. I live on the third floor of it." },
      spoiled_after = { KIRKEVIK = "I hear the cake is modern now. I prayed for it. Too late, but properly.",
        HAVNHOLMEN = "The wedding was lovely. We ate the bungalow. The little couple moved out." },
      spoiled_row = "ONE... WEDDING PIE",
      spoiled = "It had four floors when it left? Now it is a bungalow. We will say it is modern.",
      hurt_label = "WEDDING CAKE, LOWER" },

    { id = "cat", from = "HAVNHOLMEN", rounds = 3, note = "FIND AGDA'S CAT",
      ask = "The cat went off with a boat again. Grey, one ear, proud. Somebody has her. Ask in the villages until you find her, and bring her home.",
      how = "Any village will do. If she has moved on, ask in the next one. She always moves on.",
      row = "HAVE YOU SEEN A CAT?",
      says = { "Grey, one ear? She was here. She ate, complained and left on the next boat. We thought she was from the council.",
        "Oh yes. She slept in the good chair for two days. Nobody dared to sit. Then she took another boat.",
        "That is your cat? Take her. Please. She has been managing us since Monday." },
      found = "CAT, DISPLEASED",
      back = "I BROUGHT THE CAT",
      done = "There you are, you terrible animal! ...The cat, I mean. You are wonderful. She will be gone by Friday.",
      after = { HAVNHOLMEN = "It is Friday. Do not ask about the cat." } },

    { id = "book", from = "GJESTEHAVN", rounds = 3, note = "GET THREE NAMES", aboard = "GUEST BOOK",
      counted = true,
      ask = "The guest book has one name in it, and it is mine. Take it round. Three names, from three villages!",
      how = "Any three villages will do. One name from each, and then bring it home. Do not let them read the first page.",
      row = "SIGN THE BOOK, PLEASE",
      says = { "Is it a contract? No? Then I sign. Nice book. I put that I enjoyed the breakfast.",
        "Who is this first name, seven times? Oh. I will write large, to help him.",
        "I will sign for the dog too. He was very fond of the idea." },
      back = "THREE NAMES!",
      done = "Three guests! Four, with the dog! We are nearly full. I must find out about towels.",
      after = { GJESTEHAVN = "I found out about towels! You need more than one. It changes everything." } },

    { id = "bill", from = "FISKEVÆR", to = "SALTVIKA", aboard = "A BILL FOR SALTVIKA",
      ask = "Tore in Saltvika owes me for a herring. From 1996. Give him this bill, and look sad.",
      row = "A BILL, I AM AFRAID",
      done = "One herring! I sent that herring back! ...Fine. I will pay. In herring. Next year.",
      pip = "Saltvika. Look sad, skipper. Sadder. Good.",
      after = { ["FISKEVÆR"] = "He paid! In herring. The same herring, I think. I know that look.",
        SALTVIKA = "You have not brought another bill? Then sit down. The coffee is free. I checked." },
      -- That one has been opened.
      since = { story = "letter", after = {
        ["FISKEVÆR"] = "He paid! In herring. Not the same one, this time. There is nothing in it. I looked.",
        SALTVIKA = "You have not brought another bill? Then sit down. The coffee is free. I checked." } } },

    { id = "piano", from = "GJESTEHAVN", to = "KIRKEVIK", big = true, aboard = "PIANO FOR KIRKEVIK",
      ask = "The piano must go to the vicar. I play it every night. That is why the guests have not come, says my wife.",
      row = "SOMEBODY ORDER A PIANO?",
      done = "A piano! We had an organ, but it went to sea. Put it where the moss is. It will like the moss.",
      pip = "Kirkevik. The piano has been humming since we left.",
      after = { GJESTEHAVN = "It is so quiet now. I sing instead. Still no guests.",
        KIRKEVIK = "We sang to the piano on Sunday. All five of us. The gulls left before the end." } },

    { id = "cow", from = "SALTVIKA", to = "HAVNHOLMEN", big = true, aboard = "COW FOR HAVNHOLMEN",
      ask = "The cow is going to Havnholmen for a holiday. She likes to stand and look forward. If she moos, turn left.",
      row = "YOUR COW, MADAM",
      done = "Rosa! She comes every year. She takes the room with the view. The cat has already complained.",
      pip = "Havnholmen. The cow wants to know if there is breakfast.",
      after = { SALTVIKA = "Rosa sent a card. It is a leaf. She is having a lovely time.",
        HAVNHOLMEN = "The cow climbs the lighthouse stairs. Up is easy. We are thinking about down." } },

    { id = "bell", from = "KIRKEVIK", to = "GRYTHOLMEN", big = true, aboard = "BELL FOR GRYTHOLMEN",
      ask = "We have prayed for the bell, and it is still flat. The cook in Grytholmen wants it. Do not ask what for.",
      row = "ONE BELL, FLAT",
      done = "Turn it over! There! The biggest soup pot in the north. And when dinner is ready, we hit it.",
      pip = "Grytholmen. We are ringing. It is not me.",
      after = { KIRKEVIK = "It is peaceful without the bell. Nobody knows when to come.",
        GRYTHOLMEN = "The soup tastes a little of hymns. People take their hats off to it." } },

    { id = "exhibition", from = "NORDVÅG", to = "GJESTEHAVN", big = true, gentle = true,
      aboard = "THE COD FOR GJESTEHAVN",
      ask = "The cod is going on tour! To Gjestehavn. NO jumping. It is very old, and it is very... dry. Do not ask why.",
      row = "PRESENTING: THE COD",
      done = "The cod! In my harbour! I shall sell tickets. I shall buy the first one, to start the queue.",
      pip = "Gjestehavn. The cod travels better than you do.",
      after = { ["NORDVÅG"] = "Everybody there has seen it? Both of them? It is a sensation!",
        GJESTEHAVN = "I have looked at the cod for days. I think it is a little bit plaster. I bought another ticket." },
      spoiled_row = "THE COD, IN TWO PARTS",
      spoiled = "It has... opened. Is that newspaper inside? From 1974? Now I have a cod AND something to read.",
      spoiled_after = { ["NORDVÅG"] = "They say it fell apart from pride. I believe that. I have glue.",
        GJESTEHAVN = "I put the front at one end of the harbour and the back at the other. BIGGEST COD IN THE WORLD." },
      hurt_label = "THE COD, IN TWO PARTS" }
  },

  -- Asked for ever of whoever has the bigger boat, as SMALL below.
  bulky = {
    { "A SOFA", function(to) return "The sofa goes to " .. to .. ". My uncle is asleep on it. He will not notice." end,
      function() return "The sofa! And uncle! We sent him away in the spring, on that same sofa." end },
    { "HALF A HOUSE", function(to) return "Half a house, for " .. to .. ". They have the other half. We could not agree." end,
      function() return "The other half! Now we have two doors and can stop speaking to each other properly." end },
    { "A SMALLER BOAT", function(to) return "Take this boat to " .. to .. ". In your boat. No, it floats very well. That is not the point." end,
      function() return "Our boat! It arrives by boat. It has always been lazy." end },
    { "ROCKS", function(to) return "They want rocks in " .. to .. ". They have rocks. They want ours. Do not ask me, I sell rocks." end,
      function() return "Lovely rocks. Put them with the other rocks. No, a little to the left." end },
    { "A SNOWMAN", function(to) return "This snowman is for " .. to .. ". There is no hurry. There is a little hurry." end,
      function() return "Is it a bucket, a carrot and a scarf? It is just like the one last year. Thank you." end }
  },

  -- Asked for ever, everywhere, of anybody: { label, asked, thanked }. Both take the other village's name.
  small = {
    { "MITTENS", function(to) return "My sister in " .. to .. " is cold. She is always cold. Take her these mittens. All seven." end,
      function() return "Seven mittens. She still thinks I have a friend with one hand." end },
    { "A CHAIR", function(to) return "This chair belongs in " .. to .. ". It has been here since a party in 1974." end,
      function() return "The chair! We have been standing since 1974. Sit down. No, not you. Well, you too." end,
      since = { story = "letters", -- By now they come out by themselves.
        [2] = function(to) return "This chair belongs in " .. to .. ". No, not the good one. The good one stays where it is, until we know." end,
        [3] = function() return "A chair! Put it beside the good one. ...No, do not sit there. We are only looking at them." end } },
    { "A GOOSE", function(to) return "Take this goose to " .. to .. ". Do not look it in the eye." end,
      function() return "There he is. You looked him in the eye, did you not. I am sorry. He will write to you now." end },
    { "A LETTER", never = "SILDVIK", function(to) return "A letter for " .. to .. ". The postman has gone fishing. He took the other letters as bait." end,
      function() return "A letter! It says that somebody is coming with a letter." end,
      since = { story = "letters",
        [2] = function(to) return "A letter for " .. to .. ". The postman has put down his rod, and does not know what to do with his hands. So: you." end,
        [3] = function() return "ANOTHER letter? We have only just stopped reading the first one." end } },
    { "A CLOCK", function(to) return "They keep asking the time in " .. to .. ". Give them this clock. It is right twice a day." end,
      function() return "At last. Half past four. It has always felt like half past four here." end },
    { "JAM", function(to) return "Cloudberry jam for " .. to .. ". One jar. If there are two when you get there, do not open the other." end,
      function() return "Jam! From them? We must have done something right. Or they want the ladder back." end },
    { "AN ANCHOR", function(to) return "They have lost their anchor in " .. to .. ". Take ours. We are not going anywhere." end,
      function() return "An anchor! Good. ...You did not pass a boat on the way? Blue? Nobody in it?" end }
  }
}
