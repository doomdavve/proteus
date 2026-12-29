-- Who lives where: { name, greeting, what they say to a friend, news }. News that somebody else there
-- tells is { their name, text }.
-- LOOKS finish "Look for ..."; PIP, KNOWN and FRIENDLY are the radio's words on the way in, with at
-- most 64 characters: to friends in that village, to anyone we have helped, and to any friends.
-- LATER has what takes the place of that once what a STORY carries has been fetched, and of the ASK
-- in modules/talk.lua. modules/changed.lua has more of them. WITHOUT is a story that must not have been told.
-- A place that VILLAGES does not name, as in the worlds that players make, gets one of STRANGERS.
local people = {
  looks = {
    SALTVIKA = "red boathouses, painted on purpose",
    HAVNHOLMEN = "blue houses and a lighthouse",
    KIRKEVIK = "a white church",
    ["NORDVÅG"] = "red houses with grass on top, and a very large cod",
    GRYTHOLMEN = "houses like a sweet shop, and a steaming pot",
    ["SKJÆRVIK"] = "black houses, yellow houses, and a proud cormorant",
    GJESTEHAVN = "a great many jetties and no guests",
    ["FISKEVÆR"] = "a fishing quay, or the smell of one",
    SILDVIK = "a long jetty, and a man with a rod"
  },
  pip = {
    SALTVIKA = "Tore is on the quay. He has told the fish we are coming.",
    HAVNHOLMEN = "Agda is blinking the lamp at us. In the daytime, too.",
    KIRKEVIK = "The vicar is waving. Or conducting. It is hard to say.",
    ["NORDVÅG"] = "Ingrid is polishing the cod. That is for us.",
    GRYTHOLMEN = "They have put our bowl out. I do not eat. I am touched.",
    ["SKJÆRVIK"] = "Halvard nodded. In Skjærvik that is a parade.",
    GJESTEHAVN = "Our sign is still up. It still says no mooring.",
    ["FISKEVÆR"] = "Ragna is smiling. Count the herring.",
    SILDVIK = "The rod nodded. Only the rod, but it was for us."
  },
  known = {
    "Someone looked up. I think they know the boat.",
    "They remember us here. Sit up straight."
  },
  friendly = {
    "They are waving already. Wave back, skipper. I have no arms.",
    "Friends of ours. I told them you were taller.",
    "They saved us the good place. It is the wet one, by the quay."
  },
  villages = {
    SALTVIKA = { "TORE, FISHERMAN", "Home again. Your coffee is where you left it. It has a skin now.",
      "There you are! I made new coffee. I made it on Tuesday.", {
      "The cod were here this morning. They left when they heard you coming.",
      "Wind from the west, the herring is in, and the postman up in Sildvik uses the letters for bait. An ordinary summer.",
      "My wife says I talk to the fish. The fish have never complained.",
      "I painted the boathouse red. It was red before, but now it is on purpose." } },
    HAVNHOLMEN = { "AGDA, LIGHTHOUSE KEEPER",
      "Mind the step. There is no step, but people like to be warned.",
      "I saw you from the lamp. I made it blink. Did you see? It always blinks.", {
      "The light goes round all night. So does the cat.",
      "A ship thanked me on the radio in 1987. I have it written down.",
      "Blue houses, white houses. We had a vote. Nobody has mentioned it since." } },
    KIRKEVIK = { "THE VICAR", "Welcome. The service is over, unless you want one.",
      "My favourite sailor. I say that to all of them, but I look at you.", {
      "The bell is a little flat. We pray for it.",
      "I used to write to the bishop. But the postman lives in Sildvik, and uses the letters for bait. The herring must be very pious by now.",
      "Eleven came on Sunday. Four of them were gulls.",
      "Someone has moss on their roof and pride in their heart. I name no names. It is Nordvåg." } },
    ["NORDVÅG"] = { "BIG INGRID", "Have you seen the cod? Of course you have seen the cod.",
      "You may touch the cod. Not the tail. Nobody touches the tail.", {
      "It is the biggest ever landed. We measured it from the far end.",
      "We mow the roof on Thursdays. Last week the sheep did it.",
      "A man from Skjærvik said it was plaster. He swam home." } },
    GRYTHOLMEN = { "THE COOK", "Sit down. There is soup. There is always soup.",
      "Your own bowl! We wrote your name in it. You see it when you finish.", {
      "The pot has not been empty since 1911. Nor washed.",
      "The secret is salt. The sea does most of the work.",
      "Pink house, yellow house. We ran out of quarrel before we ran out of paint." } },
    ["SKJÆRVIK"] = { "OLD HALVARD", "Hm.", "Hm. You.", {
      "Tar. That is what a house wants. Tar.",
      "Your boat leans a little. So do you. I only mention it.",
      "You are Swedish. I have nothing to add.",
      "The cormorant has been drying its wings since Easter. We think it is showing off.",
      "It is plaster, you know. The cod." } },
    GJESTEHAVN = { "THE HARBOUR MASTER", "Guests! We have a harbour for that. This is it.",
      "Our regular! I have put up a sign with your name. It says NO MOORING, but warmly.", {
      "Mooring is free. Leaving is also free. I have not found the business in it yet.",
      "I have the best view of the sea. It is the same one, but I have it.",
      "The blue and yellow flag is my wife's. Like yours! She put it up for a weekend, in 1974.",
      { "HIS WIFE", "I came for a weekend, and I meant to see all the islands. I have seen this one." },
      { "HIS WIFE", "He wants me to sign the guest book. A guest is somebody who goes home." } } },
    ["FISKEVÆR"] = { "RAGNA, FISH BUYER",
      "If you are selling, it is a bad year. If you are buying, it is a good one.",
      "For you, the friend's price. It is higher, but I smile.", {
      "I pay by the kilo and listen for free.",
      "Fine herring from Sildvik again. The postman catches it up there. On letters. I pay by the kilo, and do not read.",
      "The scales are honest. It is the fishermen that vary.",
      "A Swedish boat. We do not hold it against you. I write it down, that is all." } },
    -- He talks about fishing. Everybody else says what he is.
    SILDVIK = { "A MAN WITH A ROD", "Sh. They are listening.",
      "Ah, it is you. Sit down. Slowly. There is one that is nearly interested.", {
      "Herring. Only herring. But what herring!",
      "Worms? No. I gave up worms. They never did anything for me.",
      "I only came out for an hour. It is such a lovely day.",
      "It is all in the bait. Thin, and dry, and folded twice. They cannot leave it alone." } }
  },
  later = {
    { story = "exhibition",
      looks = { ["NORDVÅG"] = "red houses with grass on top, and two very large hooks" },
      pip = { ["NORDVÅG"] = "Ingrid is polishing the hooks. That is for us." },
      villages = {
        ["NORDVÅG"] = { "BIG INGRID", "Have you come to see the cod? It is out.",
          "You may touch the hooks. Not the left one. Nobody touches the left one.", {
          "It is the biggest ever landed. Now it is also the one that has been farthest.",
          "We mow the roof on Thursdays. Last week the sheep did it.",
          "A man from Skjærvik said it was plaster. He swam home." } } } },
    -- He has seen the letter. His rod is on the jetty.
    { story = "postman",
      looks = { SILDVIK = "a long jetty, and a man with a cap and no rod" },
      pip = { SILDVIK = "The rod is lying down. I have never seen it rest." },
      ask = { SILDVIK = "Ask. I would rather answer than begin." },
      villages = {
        SILDVIK = { "THE POSTMAN", "I am still thinking of how to say it. It has to be short.",
          "It is you. Sit down. You need not be quiet, I am not fishing.", {
          "I had a chair, at the end of the table. I hardly dared to sit in it.",
          "This cap is heavier than the rod. I had forgotten that.",
          "I have been meaning to mention it. Once I was really on my way.",
          "The herring have come up to look. They do not know what to do with themselves." } } } }
  },
  strangers = {
    { "A MAN WITH A BUCKET", "Oh! A visitor. I will tell the others when I find them.",
      "You again! I found one of the others. He sends his regards.", {
      "Nothing ever happens here. You are the news.",
      "The bucket? It is for later." } },
    { "A WOMAN MENDING NETS", "Hold this end. No, the other end. Thank you.",
      "Good, you know which end to hold. That takes most people a year.", {
      "A net is only holes, tied together. I try not to think about it.",
      "The wind will turn tomorrow. Or it will not. I am right every time." } },
    { "TWO CHILDREN", "Is that your boat? Is it fast? Can we have it?",
      "It is our captain! We told everyone you are our captain. Is that all right?", {
      "Grandfather says there is a serpent. He says it when it is bedtime.",
      "We waved at you. You have to wave back. It is the law." } }
  }
}

for _, more in ipairs(require("changed")) do people.later[#people.later + 1] = more end
return people
