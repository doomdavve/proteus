-- What the player can ask about. A TOPIC is known once somebody has said one of its WORDS, in small
-- letters, and can then be asked about everywhere. ASK is how they let us, and SAYS their answers,
-- by village, in turn; ANY is for everybody else. AFTER a STORY has been told, or TOLD in a certain
-- way, or when what was carried BROKE or did not, or while it is ABOARD, other answers come first,
-- or INSTEAD of the ordinary ones. Texts have at most 160 characters.
--
-- Nobody gives away more than docs/LOFOTEN_STORY.md lets them, and Halvard never says anything that
-- is not true: when it would tell too much, he says that he would rather not.
return {
  topics = {
    { id = "soup", label = "ABOUT THE SOUP", words = { "soup" } },
    { id = "cod", label = "ABOUT THE COD", words = { "the cod", "my cod", "large cod" } },
    { id = "halvard", label = "ABOUT OLD HALVARD", words = { "halvard" } }
  },
  ask = {
    ["NORDVÅG"] = "Ask away. If it is about the cod, ask louder.",
    GRYTHOLMEN = "Ask. Not what is in it.",
    ["SKJÆRVIK"] = "Ask, then. But think first. I cannot help what I answer.",
    SALTVIKA = "Ask. If I do not know, I will ask the fish.",
    KIRKEVIK = "Ask. I may have to look it up.",
    SILDVIK = "Ask. But quietly. And not about worms.",
    ANY = "Ask. We have all day. We usually do."
  },
  says = {
    soup = {
      GRYTHOLMEN = { "What is in it? Soup. What kind? Warm. Next question.",
        "Everybody asks what is in the soup. Nobody asks how it is. It is well, thank you.",
        "People have wept over my soup. That was in 1974. Now they sail past, and I wave at them with the ladle.",
        after = { { story = "soup", "His bowl is standing on his step. Empty! You can see it from the water. I have asked everybody who comes." } } },
      ["SKJÆRVIK"] = { "No soup.", "I said no soup. I did not say why. You noticed that. Hm.",
        "You may ask a third time. People do. No soup.",
        after = { { story = "soup", instead = true,
          "The bowl is on the step. It is empty. Those are the facts. Do not ask me for an opinion.",
          "I said no soup. Then there was soup. Both are true." } } },
      ["NORDVÅG"] = { "His soup? I had it once. It was the best I ever had. We do not talk, he and I.",
        "He looks away when he hears my name. I look at the cod. It works very well." },
      SALTVIKA = { "My brother's soup? I said one thing about it. One! It was praise. You should have seen his face.",
        "I have told the fish what I said. They went quiet too." },
      ["FISKEVÆR"] = { "He makes fish soup, and buys no fish from me. I only mention it. I have written it down." },
      KIRKEVIK = { "Somebody brought a pot of it to church once. It is the longest that anyone has stayed." },
      HAVNHOLMEN = { "When the wind is right you can smell it from the lamp. The cat goes out and stands in it." },
      GJESTEHAVN = { "I offered him a contract. Soup for all my guests. He asked how many. We left it there." },
      SILDVIK = { "Soup is a waste of a good herring. A herring wants to be talked to first." },
      ANY = { "The soup in Grytholmen? They say that it is very good, and that one should not ask." } },
    cod = {
      ["NORDVÅG"] = { "How long is it? Longer than you think. How heavy? Lighter than you think.",
        "I polish the head, and I polish the tail. The middle I only pat.",
        "Nine people carried it, and a tenth walked in front and said: Mind the cod. I say it myself now.",
        after = { { story = "cod", told = "truth", "COD, PARTLY. That is what my sign says. They come closer to read it. It has been good for the ends." },
          { story = "exhibition", instead = true, aboard = true,
            "It is on tour! It is in your boat. I can see its tail from here. Why are you still standing there?" },
          { story = "exhibition", instead = true,
            "It is in Gjestehavn. I can see it from here. I polish the hooks. It is not the same.",
            "He waves at me every morning, and points at it. I know where it is!" },
          { story = "exhibition", broke = true, "They say that it is in two places at once now. No other cod has done that." } } },
      ["SKJÆRVIK"] = { "Plaster. Good plaster. My cousin is careful.",
        "The head is cod. The tail is cod. Ask me something else.", "Hm.",
        after = { { story = "cod", told = "lie", "There are two photographs of it on my quay. Framed. I look at the frames." } } },
      GRYTHOLMEN = { "What cod? I know nothing about a cod. I was in the kitchen.",
        "Is something burning? I think that something is burning. I must go and look at it for a while." },
      SALTVIKA = { "I saw it landed. It was as long as a boathouse. Now it is as long as a boathouse and a bit." },
      ["FISKEVÆR"] = { "I have weighed it. Twice. I would rather not say more. The scales would." },
      KIRKEVIK = { "They wanted me to bless it. I said that it looked content as it was." },
      HAVNHOLMEN = { "The cat sat in front of it for a whole day. Then she came home, and would not talk about it." },
      GJESTEHAVN = { "You can see it from here! She waves at me, too. I point at the harbour, and she goes on waving.",
        after = {
          { story = "exhibition", instead = true, aboard = true,
            "Is that... in your boat? For me? Do not say anything. Put it down gently, and then say it." },
          { story = "exhibition", instead = true, broke = false,
            "It hangs on my jetty, where everybody can see it. I have sold two tickets. My wife says that both were mine." },
          { story = "exhibition", instead = true, broke = true,
            "The front is there, and the back is over there. One has to walk in between. It takes a while. It is very big." } } },
      SILDVIK = { "That size? I would not know what to put on the hook." },
      ANY = { "The big one, in Nordvåg? My uncle has seen it. He has told us. And told us." } },
    halvard = {
      ["SKJÆRVIK"] = { "I am not old. I am practising. It has to be right when the time comes.",
        "Old Halvard, they say. I have never said it. You can check.",
        "I sit. It is harder than it looks." },
      GRYTHOLMEN = { "He never takes soup. I could live with a reason. He says Hm. It is the Hm that hurts.",
        after = { { story = "soup", instead = true,
          "One bowl. After all these years! He has not said a word about it. I listen for it at night." } } },
      ["NORDVÅG"] = { "He came to see the cod. We asked him what he thought of it, and he TOLD us. Who does that?",
        "We threw him in the harbour. He said that the water was cold. One cannot even argue with him." },
      SALTVIKA = { "Old? We went to school together. I sat behind him. He was tired already then." },
      ["FISKEVÆR"] = { "He is the only one who says that my scales are right. I gave him a herring. He said that it was small." },
      KIRKEVIK = { "I asked him once if he had enjoyed the sermon. He thought about it. The end, he said." },
      HAVNHOLMEN = { "A bride asked him if she was beautiful. He thought for a long time. He said that it was a very nice dress." },
      GJESTEHAVN = { "He looked at my harbour once. Big, he said. I think about that when I am low." },
      SILDVIK = { "He sat here once. Nothing is biting, he said. He was right. He was right for four hours." },
      ANY = { "In Skjærvik? Never ask him how you look. We had a cousin who did." } }
  }
}
