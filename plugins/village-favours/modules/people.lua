-- Who lives where: { name, greeting, what they say to a friend, news }.
-- LOOKS finish "Look for ..."; PIP, KNOWN and FRIENDLY are the radio's words on the way in, with at
-- most 64 characters: to friends in that village, to anyone we have helped, and to any friends.
-- A place that VILLAGES does not name, as in the worlds that players make, gets one of STRANGERS.
return {
  looks = {
    SALTVIK = "red boathouses, painted on purpose",
    HAMNHOLM = "blue houses and a lighthouse",
    KYRKVIK = "a white church",
    NORDVAG = "red houses with grass on top, and a very large cod",
    GRYTHOLM = "houses like a sweet shop, and a steaming pot",
    SKARVIK = "black houses, yellow houses, and a proud cormorant",
    GASTHAMN = "a great many jetties and no guests",
    FISKELAGE = "a fishing quay, or the smell of one"
  },
  pip = {
    SALTVIK = "Tore is on the quay. He has told the fish we are coming.",
    HAMNHOLM = "Agda is blinking the lamp at us. In the daytime, too.",
    KYRKVIK = "The vicar is waving. Or conducting. It is hard to say.",
    NORDVAG = "Ingrid is polishing the cod. That is for us.",
    GRYTHOLM = "They have put our bowl out. I do not eat. I am touched.",
    SKARVIK = "Halvard nodded. In Skarvik that is a parade.",
    GASTHAMN = "Our sign is still up. It still says no mooring.",
    FISKELAGE = "Ragna is smiling. Count the herring."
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
    SALTVIK = { "TORE, FISHERMAN", "Home again. Your coffee is where you left it. It has a skin now.",
      "There you are! I made new coffee. I made it on Tuesday.", {
      "The cod were here this morning. They left when they heard you coming.",
      "My wife says I talk to the fish. The fish have never complained.",
      "I painted the boathouse red. It was red before, but now it is on purpose." } },
    HAMNHOLM = { "AGDA, LIGHTHOUSE KEEPER",
      "Mind the step. There is no step, but people like to be warned.",
      "I saw you from the lamp. I made it blink. Did you see? It always blinks.", {
      "The light goes round all night. So does the cat.",
      "A ship thanked me on the radio in 1987. I have it written down.",
      "Blue houses, white houses. We had a vote. Nobody has mentioned it since." } },
    KYRKVIK = { "THE VICAR", "Welcome. The service is over, unless you want one.",
      "My favourite sailor. I say that to all of them, but I look at you.", {
      "The bell is a little flat. We pray for it.",
      "Eleven came on Sunday. Four of them were gulls.",
      "Someone has moss on their roof and pride in their heart. I name no names. It is Nordvag." } },
    NORDVAG = { "BIG INGRID", "Have you seen the cod? Of course you have seen the cod.",
      "You may touch the cod. Not the tail. Nobody touches the tail.", {
      "It is the biggest ever landed. We measured it from the far end.",
      "We mow the roof on Thursdays. Last week the sheep did it.",
      "A man from Skarvik said it was plaster. He swam home." } },
    GRYTHOLM = { "THE COOK", "Sit down. There is soup. There is always soup.",
      "Your own bowl! We wrote your name in it. You see it when you finish.", {
      "The pot has not been empty since 1911. Nor washed.",
      "The secret is salt. The sea does most of the work.",
      "Pink house, yellow house. We ran out of quarrel before we ran out of paint." } },
    SKARVIK = { "OLD HALVARD", "Hm.", "Hm. You.", {
      "Tar. That is what a house wants. Tar.",
      "Your boat leans a little. So do you. I only mention it.",
      "The cormorant has been drying its wings since Easter. We think it is showing off.",
      "It is plaster, you know. The cod." } },
    GASTHAMN = { "THE HARBOUR MASTER", "Guests! We have a harbour for that. This is it.",
      "Our regular! I have put up a sign with your name. It says NO MOORING, but warmly.", {
      "Mooring is free. Leaving is also free. I have not found the business in it yet.",
      "I have the best view of the sea. It is the same one, but I have it." } },
    FISKELAGE = { "RAGNA, FISH BUYER",
      "If you are selling, it is a bad year. If you are buying, it is a good one.",
      "For you, the friend's price. It is higher, but I smile.", {
      "I pay by the kilo and listen for free.",
      "The scales are honest. It is the fishermen that vary." } }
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
