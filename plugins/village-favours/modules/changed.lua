-- What people say once their letter has come, once a confession has been heard, when everybody is
-- READY, and after the PARTY: more of people.lua's LATER, in its format. The last one that fits
-- takes the place of those before it, so they are in the order of the story.
return {
  { story = "letters",
    ask = { SILDVIK = "Ask. I would rather answer than begin." },
    pip = { SILDVIK = "The rod is lying down. He has stopped looking at it." },
    villages = {
      SILDVIK = { "THE POSTMAN", "I would come with you. But then they would see me.",
        "It is you. Have they read them? ...No. Do not tell me. Sit down.", {
        "I look under the bed all the same. There is a slipper. I had missed it.",
        "The mice have moved out. They had finished.",
        "I had a chair, at the end of the table. I hardly dared to sit in it.",
        "I practise on the herring. I say: It was me. They look at me. It is a beginning." } } } },

  { story = "read SALTVIKA", villages = {
    SALTVIKA = { "TORE, FISHERMAN", "Home again. Sit down! ...Not there. That one belongs to somebody.",
      "There you are! The coffee is from Tuesday. The chair is from 1974.", {
      "I have read the letter to the fish. They want to know what one wears.",
      "My wife has taken out her good shoes. She says that it is to air them.",
      "If there is soup again, I shall say nothing. I have practised. It is very hard.",
      "I painted the boathouse red. It was red before, but now it is on purpose." } } } },

  { story = "read HAVNHOLMEN", villages = {
    HAVNHOLMEN = { "AGDA, LIGHTHOUSE KEEPER", "Mind the chair. There really is a chair, this time.",
      "I saw you from the lamp. I made it blink. The chair did not blink. It is not that kind of chair.", {
      "The cat has slept in that chair since it came out. She was always the only one who dared.",
      "I have read the letter by the lamp, and by daylight. It says the same.",
      "A ship thanked me on the radio in 1987. This is better. It has a stamp." } } } },

  { story = "read KIRKEVIK", villages = {
    KIRKEVIK = { "THE VICAR", "Welcome. The service is over. The letter is on the door, if you want to read something.",
      "My favourite sailor! And my favourite postman. I do not say that to all of them.", {
      "I have put up the letter where the hymn numbers go. Nobody sang any better, but everybody looked up.",
      "That chair smells of tar. I have my suspicions. I have thought of painting it white.",
      "Eleven came on Sunday. Four of them were gulls. They had heard something about a party." } } } },

  { story = "read NORDVÅG",
    ask = { ["NORDVÅG"] = "Ask away! If it is about the letter, ask louder." },
    villages = {
      ["NORDVÅG"] = { "BIG INGRID", "Sit down, sit down! ...Not there.",
        "You may touch the letter. Not the stamp. Nobody touches the stamp.", {
        "I have framed it. I had the frame.",
        "I have polished that chair. It has shrunk, I think. Or I have not.",
        "We mow the roof on Thursdays. This week we did it nicely. One never knows who might look down." } } } },

  { story = "read GRYTHOLMEN", villages = {
    GRYTHOLMEN = { "THE COOK", "Sit down. There is soup. The chair? No. Take the barrel.",
      "Your own bowl! And everybody else's. I have washed them all. It took some time.", {
      "I have hung the letter over the pot. It has curled up. It looks comfortable.",
      "Can one bring soup to a party where they only want chairs? ...Can one?",
      "The pot has not been empty since 1911. Nor washed. I have only washed the bowls." } } } },

  { story = "read SKJÆRVIK", villages = {
    ["SKJÆRVIK"] = { "OLD HALVARD", "Hm. That chair is not mine.", "Hm. You. ...Not that chair.", {
      "I have read the letter. It is short. I like that in a letter.",
      "I have been asked to a party. I only mention it.",
      "The cormorant has looked at that chair all morning. It is the wrong size for a cormorant.",
      "Tar. That is what a chair wants. But it is not my chair." } } } },

  { story = "read FISKEVÆR", villages = {
    ["FISKEVÆR"] = { "RAGNA, FISH BUYER", "Are you buying or selling? If you are looking at the chair, it is neither.",
      "For you, the friend's price. Not for the chair. It is not mine to sell.", {
      "I have weighed that chair. It is four hundred grams lighter than when it came. I have looked under it.",
      "I pay by the kilo and listen for free. This week I would pay to listen.",
      "The mice have had a corner of my letter. I have entered it as postage." } } } },

  -- She sits. The hooks polish themselves.
  { story = "laugh",
    pip = { ["NORDVÅG"] = "Ingrid is sitting down. In public." },
    villages = {
      ["NORDVÅG"] = { "BIG INGRID", "Come in! Sit down! ...No, I am sitting here. It is a very good chair.",
        "It is you! I would get up, but it creaks when I do. It creaks beautifully.", {
        "I told them all: The middle is PLASTER! They said that they had wondered. For how long? I said. Since 1974, they said.",
        "Nobody touches the tail? Touch the tail! What do I care!",
        "The hooks can polish themselves.",
        "If you see him, tell him that I have kept the blanket." } } } },

  { story = "goodnight",
    pip = { HAVNHOLMEN = "Agda blinked the lamp. Once. I think that one was for us." },
    villages = {
      HAVNHOLMEN = { "AGDA, LIGHTHOUSE KEEPER", "Mind the step. There is no step, and nothing is my fault.",
        "I saw you from the lamp. I made it blink, because I felt like it.", {
        "I slept a whole afternoon. No boat ran into anything.",
        "He could have looked up. I only say that he could have looked up.",
        "The light goes round all night. So does the cat. I do not, any more." } } } },

  -- Everything has been told, and nobody likes to go first.
  { story = "ready",
    ask = { ["SKJÆRVIK"] = "Ask, then. I have got used to it." },
    pip = {
      SALTVIKA = "Tore has combed his hair. All of it, both sides.",
      HAVNHOLMEN = "Agda has polished the lamp. It looks packed.",
      KIRKEVIK = "The vicar is blessing the gulls again. Duck.",
      ["NORDVÅG"] = "Ingrid has her good shoes on. She is sitting very still.",
      GRYTHOLMEN = "He is counting bowls. He has counted everybody.",
      ["SKJÆRVIK"] = "Halvard is looking at Grytholmen. Now he is not.",
      GJESTEHAVN = "They are both out on the jetty. She has her coat on.",
      ["FISKEVÆR"] = "Ragna has shut the shop. The sign says: Back soon.",
      SILDVIK = "He has his cap on straight."
    },
    villages = {
      SALTVIKA = { "TORE, FISHERMAN", "Is it today? ...No? I only ask.",
        "There you are! I made new coffee. Today! I could not wait for Tuesday.", {
        "Everybody has a chair out, and everybody has a boat. I have looked at mine all morning.",
        "I shall say something to my brother. I know what. It is the same as last time.",
        "They say that Ragna has smiled. The fish do not believe it." } },
      HAVNHOLMEN = { "AGDA, LIGHTHOUSE KEEPER", "Mind the step. Even the step is a little nervous today.",
        "It is you! I have polished the lamp. It may have to travel.", {
        "If somebody goes, I go. I have told the cat. She has packed.",
        "One can see seven chairs from up there. Six of them are empty. The seventh is Ingrid.",
        "Nobody likes to go first. It is only water. But nobody likes it." } },
      KIRKEVIK = { "THE VICAR", "Welcome. No sermon today. Everybody is looking out of the window.",
        "My favourite sailor! I have blessed the road down to the water. It is ready when we are.", {
        "Eleven came on Sunday. They had their chairs with them.",
        "I have run out of things to bless. I have begun again from the gulls.",
        "If somebody rang a bell, people would come. That is what one has it for. I only remember it." } },
      ["NORDVÅG"] = { "BIG INGRID", "Sit down! Have you seen my good shoes? ...They are on my feet. No reason.",
        "I have my good shoes on, and nowhere to go! Do you see anybody going anywhere?", {
        "I can see Gjestehavn from here. He waved this morning. I waved back. With both arms!",
        "I have washed that blanket. One could wrap something in it.",
        "Who goes first? Not I! There would be no jetty left for the others." } },
      GRYTHOLMEN = { "THE COOK", "Sit down. There is soup. There is... a good deal of soup.",
        "Your own bowl! I have put them all out. It is only to count them.", {
        "I have made soup for nine villages. My hand slipped. For two days.",
        "One could ring for dinner. They would hear it everywhere. ...I have put the ladle down. Over there.",
        "Halvard wants soup. He said so. In words." } },
      ["SKJÆRVIK"] = { "OLD HALVARD", "Hm. Is anybody going anywhere?", "Hm. You. ...I have washed my spoon.", {
        "There is a chair here that is not mine. One ought to take it back. I have looked at the boat.",
        "Am I waiting? Hm. I would rather not say.",
        "I would not go first. I would go last, and a good way behind." } },
      GJESTEHAVN = { "THE HARBOUR MASTER", "Guests! ...Oh. One guest. No, no! One is a very good number.",
        "Our regular! I have swept the jetties. All of them. There is no reason. They were there.", {
        "There is a chair on every quay, they say. I try not to think about what that means. I think about it all day.",
        "I have taken the flags in, and looked at them, and put them out again. They are the same flags.",
        { "HIS WIFE", "He has bought another towel. Well? I said. He said that it was only a towel." },
        { "HIS WIFE", "I have my coat on. I have had it on since 1974. Somebody has to be ready." } } },
      ["FISKEVÆR"] = { "RAGNA, FISH BUYER", "The shop is shut. No, it is open. ...I do not know what it is. Come in.",
        "For you, nothing. Take a herring. Do not tell anyone.", {
        "I sold a herring today, and forgot to write it down. I have written that down.",
        "Nine villages, and not one boat has left. I have counted twice.",
        "I have weighed my good coat. It is ready." } },
      SILDVIK = { "THE POSTMAN", "I know how to say it. It is quite short.",
        "It is you. I know how to say it now. I only have to go there. That is the part that is left.", {
        "The herring are biting. I have noticed it. That is all.",
        "I have polished the horn on the cap. I blew it, once. Nobody came. They were not meant to.",
        "I had a chair, at the end of the table. I wonder if somebody has it." } }
    } },

  -- They have all been to a party, and gone home from it in each other's boats, with each other's
  -- chairs: modules/boats.lua and modules/chairs.lua say whose is where. There are visitors now, who
  -- tell some of it.
  { story = "party",
    ask = { GRYTHOLMEN = "Ask. Ask what is in it!", SILDVIK = "Ask. I have nothing left under the bed." },
    looks = { GJESTEHAVN = "a great many jetties, and boats at them" },
    pip = {
      SALTVIKA = "Tore is on the quay. That is a lighthouse on his chair.",
      HAVNHOLMEN = "The lamp is off. It is daytime. She is waving by hand.",
      KIRKEVIK = "I can hear a piano. It is moving away from the moss.",
      ["NORDVÅG"] = "Ingrid is waving. With both arms. Hold on to something.",
      GRYTHOLMEN = "He is ringing. I think that it only means dinner.",
      ["SKJÆRVIK"] = "Halvard waved. Do not tell anybody. He would stop.",
      GJESTEHAVN = "The sign is still up. Somebody has moored to it.",
      ["FISKEVÆR"] = "Ragna has a pink chair out. Nobody has said anything.",
      SILDVIK = "He is standing at the end of the jetty, with three letters."
    },
    villages = {
      SALTVIKA = { "TORE, FISHERMAN", "Home again! I have the wrong boat. Mine is in Havnholmen. This one steers itself towards the lighthouse.",
        "There you are! The coffee is from the party. It has been in two boats since.", {
        "I sailed to Havnholmen, to give the boat back. We drank coffee, and I came home in it again. I go tomorrow, too.",
        "I have told the fish everything. They asked who made the soup.",
        { "THE COOK", "I only came to borrow a spoon. ...He has given me coffee. It is from Tuesday. I am on my third cup." },
        "Agda's chair is here. It has a lamp on top. One reads better in it. I had not planned to read.",
        "My brother came by. He said nothing for an hour. It was very pleasant." } },
      HAVNHOLMEN = { "AGDA, LIGHTHOUSE KEEPER", "Mind the step. I have painted it. Now there is one.",
        "It is you! The lamp is up again. It smells of soup. The ships have remarked on it.", {
        "I only light it at night now. ...And a little in the afternoon, if it is somebody I like.",
        "Tore's boat lives here now. It smells of herring. The cat has moved into it.",
        { "TORE, FISHERMAN", "I came to change boats. Then there was coffee. Now none of us can remember which one I came in." },
        "He looked up yesterday, when he sailed past. I went in and sat down for a while.",
        "I have Halvard's chair. The cat sat down on it, and got up as a black cat. It was newly tarred." } },
      KIRKEVIK = { "THE VICAR", "Welcome! We are nine now, and a piano.",
        "My favourite sailor! Sit down. Not on that one, there is a fish on it. It is Tore's.", {
        "Somebody from Nordvåg has mowed our roof. We did not have grass on it before, he says. He could not find any.",
        "Halvard was here on Sunday. The end was good, he said. ...And then he said: The beginning, too.",
        "I bless all the boats that go out. I ask them first if there is a wheel, and who has it.",
        { "BIG INGRID", "I came to look at the roof. WHO has mowed it? It is as bald as an egg! ...He did it nicely, though." },
        "The gulls have forgiven me. I had not done anything. But it was nice of them." } },
      ["NORDVÅG"] = { "BIG INGRID", "Come in! Do you know whose boat I have? RAGNA'S! She comes here to weigh it!",
        "It is you! I have danced so that I cannot get up! Sit down! We can both sit!", {
        "He was here! With a pot! We ate it on the quay, and nobody looked at anything!",
        { "RAGNA, FISH BUYER", "I came to look at my boat, and stayed for dinner. I have written it down as maintenance." },
        "I have a boat in Fiskevær. She sends me a bill for the mooring. I send her one for the view!",
        "This is Ragna's chair. It says what one weighs. I have hung my hat over it.",
        "The hooks can hang there. One day I shall catch another. And then I EAT it!" } },
      GRYTHOLMEN = { "THE COOK", "Sit down! There is soup. There is a little less than yesterday.",
        "Your bowl is on the table. It has been on the shelf long enough.", {
        "The black boat from Skjærvik lies here at dinner time. He does not come for the soup, he says. He is only passing.",
        "I ring at six. It is flat. They come anyway. They say that they come because it is flat.",
        { "TORE, FISHERMAN", "It tastes of cod. ...I say it every time. He gives me more every time. It is the best conversation we have had." },
        "I have given back six mittens. ...Nobody wants the seventh. It fits me very well.",
        "That is the vicar's chair. One cannot lean in it. The soup has never been so well stirred." } },
      ["SKJÆRVIK"] = { "OLD HALVARD", "Hm. Sit down. ...Any chair.", "Hm. You. ...I have kept you a chair. It is only a chair.", {
        "My back? What about it? ...Oh. It hurts. In the daytime.",
        "Somebody has left a pink boat here. I have looked at it. It wants tar.",
        { "THE COOK", "I brought him a pot. He said: Good. I asked him to say it again, and he did. ...That was yesterday. I ought to go home." },
        "That is Ingrid's chair. There is room for two in it. I have measured. ...I only mention it.",
        "I said one word at that party. People still talk about it. That is what comes of it." } },
      GJESTEHAVN = { "THE HARBOUR MASTER", "Guests! ...Yes! You! Write your name in the book. No, in the second book. The first one is FULL.",
        "Our regular! Take any jetty. No, not that one, he only went to buy bread.", {
        { "HIS WIFE", "That one is yours. There is a boat on it. It is not a very good likeness, but they were in a hurry." },
        "Three boats yesterday! They wanted nothing. They only lay here. I did not sleep, I was so happy.",
        { "HIS WIFE", "I have hung up my coat. It took a while to find a hook. There has never been one." },
        "The postman has been here with a letter. He wrote it himself. It says: Thank you for the chair.",
        { "HIS WIFE", "He wants to buy a third towel. I said: Well. Not: Well? ...He noticed." } } },
      ["FISKEVÆR"] = { "RAGNA, FISH BUYER", "Are you buying or selling? ...Or just coming by? People do that now. I have made a column for it.",
        "For you, the friend's price. For them, too. I have had to order a new book.", {
        "Tore has paid for a herring that he has not had yet. It is irregular. I have put a flower by it.",
        "Halvard danced for two hours and ten minutes. I had nothing else to count.",
        { "HIS WIFE", "I sailed here by myself, and I went ashore. ...He said that they were all alike. This one smells." },
        "This is the cook's chair. It is pink, with a heart. I have written: One chair. And then I wrote: One heart.",
        "Ingrid's boat weighs what it should. I had to use the quay." } },
      SILDVIK = { "THE POSTMAN", "It is you! There is post! Three letters! ...They are not to you. I only wanted to say it.",
        "Come and sit down. I have a chair. They said that I should take it home with me. I have put it by the window.", {
        "Somebody in Havnholmen has written to somebody in Saltvika. One can see it across the water. She used a STAMP.",
        "I fish with worms now. They are not as good. It is better this way.",
        { "THE HARBOUR MASTER", "I only came to see how he lives. We did not say much. It took the whole day." },
        "They write to each other now. It is mostly about soup. I do not read it. One can feel it through the paper.",
        "He asked whether I got his letter. I had got all of them. ...I say it to the herring sometimes. It was a good evening." } }
    },
    -- In the order of STRANGERS in modules/people.lua.
    strangers = {
      { "A MAN WITH A BUCKET", "Oh! Another visitor. That makes two this week. I have had to buy a bucket more.",
        "You again! I have found all of the others. They were at a party.", {
        "A boat went by here yesterday, and nobody was fishing in it. They were only going to see somebody.",
        "The bucket? It was for later. ...It is later now. I have potatoes in it." } },
      { "A WOMAN MENDING NETS", "Hold this end. No, the other end. Thank you. The last one who came could do both.",
        "Good, it is you. I have a chair now, for whoever holds the other end.", {
        "I heard a bell one evening. It was flat. I put on my shoes, and then I did not know why.",
        "The wind will turn tomorrow. Then they come from the other side. They come all the same." } },
      { "TWO CHILDREN", "Is that your boat? We have counted nine boats today! Yours is number ten. Go out and come in again!",
        "It is our captain! We are going to be captains, too. Both of us. In the same boat.", {
        "Grandfather says that there was a party, and that he danced with a serpent. Grandmother heard him say it.",
        "We waved at a boat, and it turned round and came here. We had not thought of what to say." } }
    } },
  { story = "party", without = "piano",
    pip = { KIRKEVIK = "I can hear singing. It is looking for the note." },
    villages = {
      KIRKEVIK = { "THE VICAR", "Welcome! We are nine now. We sing without a piano. One can hear where it ought to be.",
        "My favourite sailor! Sit down. Not on that one, there is a fish on it. It is Tore's.", {
        "Somebody from Nordvåg has mowed our roof. We did not have grass on it before, he says. He could not find any.",
        "Halvard was here on Sunday. The end was good, he said. ...And then he said: The beginning, too.",
        "I still think of that piano. It stands there in Gjestehavn, and is played by a harbour master.",
        "The gulls have forgiven me. I had not done anything. But it was nice of them." } } } }
}
