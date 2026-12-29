-- What people say once their letter has come, once a confession has been heard, and when everybody
-- is READY: more of people.lua's LATER, in its format. The last one that fits takes the place of
-- those before it, so they are in the order of the story.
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
    } }
}
