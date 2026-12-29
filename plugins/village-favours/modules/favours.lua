-- What people ask. A favour in STORIES is asked once, and only in a world that has its villages.
--   Carry:  to, aboard; warm = seconds until it is cold, or gentle = true for no leaps.
--   Ask:    to, note, question, answers: what the player reports decides who is pleased.
--   Rounds: rounds = how many other villages to call at, and then home again. HOW says so once
--           it is accepted: any village will do.
-- AFTER, SPOILED_AFTER: what they say of it the next time we call, by village. PIP is the radio's
-- remark on arriving with it, at most 64 characters.
-- BIG ones need the bigger boat, and are asked only of somebody who has come in her.
-- Labels have at most 23 characters, and texts 160.
return {
  stories = {
    { id = "lunch", from = "SALTVIK", to = "GRYTHOLM", aboard = "LUNCH FOR GRYTHOLM",
      ask = "My brother is the cook in Grytholm. Take him this lunch. He has soup, but he will not say what is in it.",
      row = "HERE IS YOUR LUNCH",
      done = "He sent lunch. To a cook. ...It is good. Do not tell him I said that. Tell him I said Hm.",
      pip = "Grytholm. Lunch is served. By us.",
      after = { SALTVIK = "He said Hm? About my lunch? ...That is the nicest thing he has said since 1988.",
        GRYTHOLM = "It is you, with the lunch! I have looked inside the sandwich. I still have questions." } },

    { id = "soup", from = "GRYTHOLM", to = "SKARVIK", aboard = "HOT SOUP FOR SKARVIK", warm = 300,
      ask = "Old Halvard in Skarvik never takes soup, and will not say why. Bring him some. Quickly, while it is hot!",
      row = "SOUP, STILL HOT",
      done = "Hm. ...Hm! Tell them it was acceptable. No. Tell them nothing. Is there more?",
      spoiled_row = "SOUP, NO LONGER HOT",
      spoiled = "Cold. Good. Hot soup is showing off. Tell them it was cold. It was.",
      pip = "Skarvik. Try to look warm.",
      after = { GRYTHOLM = "He wanted more? He said nothing? That is a yes. I shall frame the pot.",
        SKARVIK = "Hm. You. ...You have not got any soup with you? No. I can see that. I looked." },
      spoiled_after = { GRYTHOLM = "Cold?! We do not speak of it. We speak of it a little. Cold!",
        SKARVIK = "Hm. The cold one. I finished it. Out of spite." } },

    { id = "cod", from = "NORDVAG", to = "SKARVIK", note = "ASK SKARVIK ABOUT COD",
      ask = "They talk about my cod in Skarvik. Find out what they say. I will not be angry. I will only remember it.",
      row = "WHAT ABOUT THE COD?",
      question = "The cod? Plaster. I know plaster. My cousin made it. Now you will go and tell her, I suppose.",
      back = "ABOUT THE COD...",
      pip = "Skarvik. Ask about the cod. Casually.",
      report = "Well? What do they say in Skarvik?",
      answers = {
        { id = "truth", label = "THEY SAY IT IS PLASTER",
          says = "Plaster! ...It is plaster in the middle. The ends are cod. You are honest. I do not like it, but I respect it.",
          regard = { NORDVAG = 1, SKARVIK = 2 },
          after = { NORDVAG = "Here is the honest one. I have put up a sign. COD, IT SAYS. PARTLY.",
            SKARVIK = "You told her. Hm! And you still have both ears. Good." } },
        { id = "lie", label = "THEY ADMIRE IT",
          says = "I knew it! I shall send him a photograph. Framed. Two photographs!",
          regard = { NORDVAG = 3 },
          after = { NORDVAG = "I sent him the photographs. He has not answered. He must be moved.",
            SKARVIK = "She sent me a photograph. Of a cod. Framed. TWO. What did you say to her?" } } } },

    { id = "tar", from = "SKARVIK", to = "KYRKVIK", aboard = "TAR FOR KYRKVIK",
      ask = "The church in Kyrkvik wants tar. It does not know that yet. Give it to the vicar.",
      row = "TAR, FROM SKARVIK",
      done = "Tar. He sends it every year. We thank him, and paint the church white. Then he sails past and says Hm.",
      pip = "Kyrkvik. I smell of tar. I have no nose, and still.",
      after = { SKARVIK = "Hm. I sailed past the church. White. Again. Next year I send two.",
        KYRKVIK = "We used the tar! On the boat. Under the boat. He must never look under the boat." } },

    { id = "cake", from = "KYRKVIK", to = "HAMNHOLM", aboard = "WEDDING CAKE", gentle = true,
      ask = "A wedding cake, for Hamnholm! Four floors. Do not jump the waves. Drive as if it were a cake.",
      row = "ONE WEDDING CAKE",
      done = "Four floors! And the little couple still standing. That is more than I expected of either of them.",
      pip = "Hamnholm. Slowly. The little couple is watching.",
      after = { KYRKVIK = "All four floors! I married them. I was looking at the cake.",
        HAMNHOLM = "The wedding was lovely. There is cake left. I live on the third floor of it." },
      spoiled_after = { KYRKVIK = "I hear the cake is modern now. I prayed for it. Too late, but properly.",
        HAMNHOLM = "The wedding was lovely. We ate the bungalow. The little couple moved out." },
      spoiled_row = "ONE... WEDDING PIE",
      spoiled = "It had four floors when it left? Now it is a bungalow. We will say it is modern.",
      hurt_label = "WEDDING CAKE, LOWER" },

    { id = "cat", from = "HAMNHOLM", rounds = 3, note = "FIND AGDA'S CAT",
      ask = "The cat went off with a boat again. Grey, one ear, proud. Somebody has her. Ask in the villages until you find her, and bring her home.",
      how = "Any village will do. If she has moved on, ask in the next one. She always moves on.",
      row = "HAVE YOU SEEN A CAT?",
      says = { "Grey, one ear? She was here. She ate, complained and left on the next boat. We thought she was from the council.",
        "Oh yes. She slept in the good chair for two days. Nobody dared to sit. Then she took another boat.",
        "That is your cat? Take her. Please. She has been managing us since Monday." },
      found = "CAT, DISPLEASED",
      back = "I BROUGHT THE CAT",
      done = "There you are, you terrible animal! ...The cat, I mean. You are wonderful. She will be gone by Friday.",
      after = { HAMNHOLM = "It is Friday. Do not ask about the cat." } },

    { id = "book", from = "GASTHAMN", rounds = 3, note = "GET THREE NAMES", aboard = "GUEST BOOK",
      counted = true,
      ask = "The guest book has one name in it, and it is mine. Take it round. Three names, from three villages!",
      how = "Any three villages will do. One name from each, and then bring it home. Do not let them read the first page.",
      row = "SIGN THE BOOK, PLEASE",
      says = { "Is it a contract? No? Then I sign. Nice book. I put that I enjoyed the breakfast.",
        "Who is this first name, seven times? Oh. I will write large, to help him.",
        "I will sign for the dog too. He was very fond of the idea." },
      back = "THREE NAMES!",
      done = "Three guests! Four, with the dog! We are nearly full. I must find out about towels.",
      after = { GASTHAMN = "I found out about towels! You need more than one. It changes everything." } },

    { id = "bill", from = "FISKELAGE", to = "SALTVIK", aboard = "A BILL FOR SALTVIK",
      ask = "Tore in Saltvik owes me for a herring. From 1996. Give him this bill, and look sad.",
      row = "A BILL, I AM AFRAID",
      done = "One herring! I sent that herring back! ...Fine. I will pay. In herring. Next year.",
      pip = "Saltvik. Look sad, skipper. Sadder. Good.",
      after = { FISKELAGE = "He paid! In herring. The same herring, I think. I know that look.",
        SALTVIK = "You have not brought another bill? Then sit down. The coffee is free. I checked." } },

    { id = "piano", from = "GASTHAMN", to = "KYRKVIK", big = true, aboard = "PIANO FOR KYRKVIK",
      ask = "The piano must go to the vicar. I play it every night. That is why the guests have not come, says my wife.",
      row = "SOMEBODY ORDER A PIANO?",
      done = "A piano! We had an organ, but it went to sea. Put it where the moss is. It will like the moss.",
      pip = "Kyrkvik. The piano has been humming since we left.",
      after = { GASTHAMN = "It is so quiet now. I sing instead. Still no guests.",
        KYRKVIK = "We sang to the piano on Sunday. All five of us. The gulls left before the end." } },

    { id = "cow", from = "SALTVIK", to = "HAMNHOLM", big = true, aboard = "COW FOR HAMNHOLM",
      ask = "The cow is going to Hamnholm for a holiday. She likes to stand and look forward. If she moos, turn left.",
      row = "YOUR COW, MADAM",
      done = "Rosa! She comes every year. She takes the room with the view. The cat has already complained.",
      pip = "Hamnholm. The cow wants to know if there is breakfast.",
      after = { SALTVIK = "Rosa sent a card. It is a leaf. She is having a lovely time.",
        HAMNHOLM = "The cow climbs the lighthouse stairs. Up is easy. We are thinking about down." } },

    { id = "bell", from = "KYRKVIK", to = "GRYTHOLM", big = true, aboard = "BELL FOR GRYTHOLM",
      ask = "We have prayed for the bell, and it is still flat. The cook in Grytholm wants it. Do not ask what for.",
      row = "ONE BELL, FLAT",
      done = "Turn it over! There! The biggest soup pot in the north. And when dinner is ready, we hit it.",
      pip = "Grytholm. We are ringing. It is not me.",
      after = { KYRKVIK = "It is peaceful without the bell. Nobody knows when to come.",
        GRYTHOLM = "The soup tastes a little of hymns. People take their hats off to it." } },

    { id = "exhibition", from = "NORDVAG", to = "GASTHAMN", big = true, gentle = true,
      aboard = "THE COD FOR GASTHAMN",
      ask = "The cod is going on tour! To Gasthamn. NO jumping. It is very old, and it is very... dry. Do not ask why.",
      row = "PRESENTING: THE COD",
      done = "The cod! In my harbour! I shall sell tickets. I shall buy the first one, to start the queue.",
      pip = "Gasthamn. The cod travels better than you do.",
      after = { NORDVAG = "Everybody there has seen it? Both of them? It is a sensation!",
        GASTHAMN = "I have looked at the cod for days. I think it is a little bit plaster. I bought another ticket." },
      spoiled_row = "THE COD, IN TWO PARTS",
      spoiled = "It has... opened. Is that newspaper inside? From 1974? Now I have a cod AND something to read.",
      spoiled_after = { NORDVAG = "They say it fell apart from pride. I believe that. I have glue.",
        GASTHAMN = "I put the front at one end of the harbour and the back at the other. BIGGEST COD IN THE WORLD." },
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
      function() return "The chair! We have been standing since 1974. Sit down. No, not you. Well, you too." end },
    { "A GOOSE", function(to) return "Take this goose to " .. to .. ". Do not look it in the eye." end,
      function() return "There he is. You looked him in the eye, did you not. I am sorry. He will write to you now." end },
    { "A LETTER", function(to) return "A letter for " .. to .. ". The postman has gone fishing. He took the other letters as bait." end,
      function() return "A letter! It says that somebody is coming with a letter." end },
    { "A CLOCK", function(to) return "They keep asking the time in " .. to .. ". Give them this clock. It is right twice a day." end,
      function() return "At last. Half past four. It has always felt like half past four here." end },
    { "JAM", function(to) return "Cloudberry jam for " .. to .. ". One jar. If there are two when you get there, do not open the other." end,
      function() return "Jam! From them? We must have done something right. Or they want the ladder back." end },
    { "AN ANCHOR", function(to) return "They have lost their anchor in " .. to .. ". Take ours. We are not going anywhere." end,
      function() return "An anchor! Good. ...You did not pass a boat on the way? Blue? Nobody in it?" end }
  }
}
