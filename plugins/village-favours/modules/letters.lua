-- The words of the long story from the box under the bed until everybody is ready, which
-- modules/known.lua tells: docs/LOFOTEN_STORY.md, chapter 7. The limits are those of
-- modules/chapters.lua. Nobody but the cook, Ingrid and Halvard says what was in the soup, and not
-- before Halvard has been asked. He has said that it was good; until the party he does not say it again.
--
-- A PANEL is { text or a function of the state, rows, who = , pip = , sets = , up = }: ROWS are the
-- answers, or the ordinary menu; SETS closes a link; UP: Halvard stands up straight while it is shown.
local GOODBYE = { id = "bye", label = "GOODBYE" }
local function rows(id, label) return { { id = id, label = label }, GOODBYE } end
local function off(label) return { { id = "bye", label = label } } end

local ROD, HOST = "SILDVIK", "GJESTEHAVN"

return {
  -- The row of a link, by its id. A letter's is "read".
  labels = {
    letters = "AND THE OTHER SIX?",
    read = "A LETTER FOR YOU",
    bowls = "HOW WAS THE PARTY?",
    ate = "ABOUT THE REAL COD...",
    cook = "HALVARD HAS TOLD ME",
    laugh = "ABOUT A BLANKET...",
    margin = "INGRID LAUGHED",
    allowed = "INGRID LAUGHED",
    lamp = "ABOUT THE LAMP...",
    wheel = "DID YOU SEE A LAMP?",
    goodnight = "HE NEVER SAW IT",
    blessing = "NOBODY HAD THE WHEEL"
  },

  -- What follows, by the place and the row that was chosen. A link begins with "tale_" and its id.
  panels = {
    [ROD] = {
      tale_letters = { "Under my bed. In a box. I have always known where they were. I have not always slept.",
        rows("tale_nobody", "WHY WAS NOBODY TOLD?") },
      tale_nobody = { "When I looked up from the water, the party was over. One cannot deliver an invitation to last week.",
        rows("tale_meant", "YOU COULD HAVE SAID SO") },
      tale_meant = { "I had meant to write.", rows("tale_take", "I WILL TAKE THEM") },
      tale_take = { "Here. Six, and yours makes seven. They are somewhat read. We have mice. ...They never told anybody, either.",
        off("I AM ON MY WAY"), sets = "letters" }
    },
    SALTVIKA = {
      tale_read = { "The one that I sent back? ...Give it here. I bought a herring, I said, and not a newspaper. I would like my newspaper now.",
        rows("tale_again", "WHAT DOES IT SAY?") },
      tale_again = { "Bring your chairs. ...I have read it again. It still says so. Wait, I will get the good chair. It is not mine, so nobody has worn it.",
        rows("tale_bowls", "WHAT WAS IT LIKE THEN?"), sets = "read" },
      tale_bowls = { "What a night! And what a soup! Halvard had seven bowls. HALVARD! And he said that it was good. ...I only said what it tasted of.", sets = "bowls" }
    },
    HAVNHOLMEN = {
      tale_read = { "To me? With a stamp? Hold the lamp. No, higher. I want to see who it is from before I am glad.",
        rows("tale_again", "I HAVE THE LAMP") },
      tale_again = { "The party is on again. ...And if I start from the top, it is on again there, too. The good chair must come out. It ought to see this.",
        rows("tale_bowls", "WHAT WAS IT LIKE THEN?"), sets = "read" },
      tale_bowls = { "The lamp burned all night, and nobody went home. Halvard had seven bowls of soup, and said that it was good. Halvard! The lamp flickered.", sets = "bowls" },
      tale_lamp = { "I wave it at every boat, in the daytime too. You have noticed. ...It is because of one that I waved at once.",
        rows("tale_coat", "WHICH ONE?") },
      tale_coat = { "PLAN A. The evening after the party. She went by with the organ on her deck, and I passed my coat across the light. Twice. To say good night.",
        rows("tale_port", "THAT WAS KIND") },
      tale_port = { "Then I read in a book that two of something means: I am turning to port. So he turned. ...And there was a rock. I sank the organ.",
        rows("tale_never", "DOES HE SAY SO?") },
      tale_never = { "He has never said a word about it. That is how I know. ...You could ask him if he saw a lamp. You need not say whose.",
        off("I WILL ASK HIM"), sets = "lamp" },
      tale_goodnight = { "He did not see it? ...Neither of them?", rows("tale_notyou", "HE WAS AT THE ORGAN") },
      tale_notyou = { "Then it was not me. ...All those boats. In the daytime, too.", rows("tale_twice", "IT WAS NOT YOU") },
      tale_twice = { "But I said good night to him! TWICE! And he did not even look up!", rows("tale_sleep", "GOOD NIGHT, AGDA") },
      tale_sleep = { "...Good night. I think that I will turn it off. Only for the afternoon.", off("SLEEP WELL"), sets = "goodnight" }
    },
    KIRKEVIK = {
      tale_read = { "A letter! Is it from the bishop? ...No. It is from somebody with a ruler. One moment.",
        rows("tale_again", "TAKE YOUR TIME") },
      tale_again = { "I have read it twice, once aloud. The gulls were moved. ...We were asked, then. All the time. I will put the chair where one can see it.",
        rows("tale_bowls", "WHAT WAS IT LIKE THEN?"), sets = "read" },
      tale_bowls = { "People wept into the soup. Halvard had seven bowls, and said that it was good. I have used it in a sermon. Without names.", sets = "bowls" },
      tale_blessing = { "On PLAN A? She was the first boat that I ever blessed. ...Would you say that again?",
        rows("tale_held", "HE LET GO OF THE WHEEL") },
      tale_held = { "So the blessing held. ...Until he took his hands off.", rows("tale_bless", "IT SEEMS SO") },
      tale_bless = { "Wait there! I must bless something. Your boat. Hold still. That wheelbarrow. And you four. ...Three. ...Four.",
        off("AMEN"), sets = "blessing", pip = "I have been blessed. I think it went in through the antenna." }
    },
    ["NORDVÅG"] = {
      tale_read = { "To ME? Stand back! I need room to read.", rows("tale_again", "I AM STANDING BACK") },
      tale_again = { "Same place! Bring your chairs! ...I told everybody that I knew why they never asked us. I knew nothing at all. Do not tell them that.",
        rows("tale_chair", "WHOSE CHAIR IS THAT?"), sets = "read" },
      tale_chair = { "Not mine. It is small, and pink, and it came home with us that night. I have never dared to sit in it. One hears a creak, and then one is alone." },
      tale_laugh = { "What blanket? ...Who has been talking about a blanket?", rows("tale_sorry", "THE COOK. HE IS SORRY.") },
      tale_sorry = { "HE is sorry? I knew who it was the minute I unfolded it! I have thought all this time that he stood over there and laughed at ME.",
        rows("tale_ha", "HE WAS AFRAID OF YOU") },
      tale_ha = { "Of me? ...Ha! HA! No, stop. He has been... and I have been... Wait. I must sit down.",
        rows("tale_three", "IT WAS VERY GOOD SOUP"), sets = "laugh", pip = "That is the good chair. Nobody tell her." },
      tale_three = { function(s)
        local told = s.told and s.told.cod
        return "I had three bowls of it! ..." .. (told == "lie" and "And YOU said that they admired it! I sent the man two photographs! FRAMED!"
          or told == "truth" and "And you stood there and told me that it was plaster. ME! I nearly laughed then. I was so close."
          or s.broke and s.broke.exhibition and "And when it came apart, they all stood round it and said nothing. How kind people are!"
          or "Nine people carried it there, and one blanket carried it home. And nobody ever asked!")
      end }
    },
    GRYTHOLMEN = {
      tale_read = { "For the kitchen? ...Is it about the ladle?", rows("tale_again", "I DO NOT THINK SO") },
      tale_again = { "Bring your chairs. ...Only chairs? I have looked on the back, too. It does not say a word about the soup. That is kindly meant, I think.",
        rows("tale_chair", "WHOSE CHAIR IS THAT?"), sets = "read" },
      tale_chair = { "Somebody forgot it that night. I have had it under a cloth, so that it should not get soup on it. Everything else has." },
      tale_cook = { "Told you what? He never tells anybody any... All seven bowls? ...Wait. I must hold on to the pot.",
        rows("tale_good", "HE SAID IT WAS GOOD") },
      tale_good = { "I thought that he was being polite. ...He has never been polite. Come round here. Behind the pot. The steam is thickest there.",
        rows("tale_care", "WHAT IS IT?") },
      tale_care = { "Ingrid put it down by the kitchen, and said: Take care of the cod. ...So I took care of it. I am a cook.",
        rows("tale_ends", "AND THEN?") },
      tale_ends = { "When I understood what she had meant, there were two ends left. I sent them home in a blanket. It was a good blanket.",
        rows("tale_dare", "DOES SHE KNOW?") },
      tale_dare = { "Somebody ought to tell her. Somebody with a boat. ...I do not dare. She is so very big, and I am so very sorry.",
        off("I WILL TELL HER"), sets = "cook" }
    },
    ["SKJÆRVIK"] = {
      tale_read = { "Hm. It is to me. It says so on the front. One cannot argue with that.",
        rows("tale_again", "WHAT DOES IT SAY?") },
      tale_again = { "That I was asked. ...Hm. I have read it again. I was.",
        rows("tale_chair", "WHOSE CHAIR IS THAT?"), sets = "read" },
      tale_chair = { "Not mine. I took the wrong one home. I have told people so. They said: Hm, Halvard." },
      tale_ate = { "The real one. ...Hm. Nobody has ever called it that. Think, now. If you ask me, I will answer.",
        rows("tale_became", "WHAT BECAME OF IT?") },
      tale_became = { "I ate it. Seven bowls.", rows("tale_seven", "SEVEN BOWLS?"), sets = "ate", up = true,
        pip = "He is standing up straight. I do not think he has noticed." },
      tale_seven = { function(s)
        return (not s.done.soup and "Seven. " or s.broke and s.broke.soup and "Eight, with the cold one. " or "Eight, with yours. ")
          .. "My cousin came by with his plaster that week, and I understood. I waited for somebody to ask. ...Ah. My back."
      end },
      tale_allowed = { "...", rows("tale_may", "HALVARD?") },
      tale_may = { function(s)
        return "Does that mean that I may have soup?" .. (s.done.soup and (s.broke and s.broke.soup and " ...Hot, this time." or " ...While people look, I mean.") or "")
      end, off("I THINK SO"), sets = "allowed" }
    },
    ["FISKEVÆR"] = {
      tale_read = { "To me. Wait, I weigh it first. ...Nine grams. With the corners, it would have been ten.",
        rows("tale_again", "YOU CAN OPEN IT NOW") },
      tale_again = { "The party is on again. ...I wrote that they had it without us. It is in the book, in ink. I have never been wrong in the book.",
        rows("tale_bowls", "WHAT ELSE IS IN IT?"), sets = "read" },
      tale_bowls = { "The year before. Eleven doors. One lamp. Soup, Halvard: seven bowls. Remark: good. ...I asked him to repeat it, and he did.", sets = "bowls" },
      tale_margin = { "About the cod? ...Then one may speak of it. It gained forty kilos in three weeks. It was dead at the time.",
        rows("tale_scales", "IT WAS PLASTER") },
      tale_scales = { "Then it was not my scales. ...It was not my scales! One moment. The book. 1974. C, for cod.",
        rows("tale_blot", "TAKE YOUR TIME") },
      tale_blot = { "There. In the margin. Plaster, 40 kg. ...Do not breathe on it. I must blot it.", sets = "margin" }
    },
    [HOST] = {
      tale_wheel = { "Which lamp?", rows("tale_evening", "ON PLAN A, THAT EVENING") },
      tale_evening = { "Oh. THAT evening. ...No. I saw no lamp. I was not looking where we were going.",
        rows("tale_organ", "WHERE DID YOU LOOK?") },
      tale_organ = { "At the organ. It stood there on the deck, in that light, and I had always wanted to try. ...So I let go of the wheel. Only for one hymn.",
        rows("tale_hums", "DOES YOUR WIFE KNOW?"), sets = "wheel", next = "tale_hums" },
      tale_hums = { "He hums it in his sleep. It always stops at the same place.", who = "HIS WIFE" }
    }
  },

  -- The notebook. The letters have a line of their own, and so do the cod and the lamp.
  notes = {
    letters = "SIX MORE LETTERS",
    read = "LETTERS TO DELIVER", -- And how many.
    bowls = "ASK ABOUT THE PARTY",
    ate = "SEVEN BOWLS. HALVARD?",
    cook = "TELL THE COOK",
    laugh = "TELL INGRID. GENTLY.",
    both = "TELL RAGNA AND HALVARD",
    margin = "TELL RAGNA",
    allowed = "TELL HALVARD",
    lamp = "AGDA AND THE LAMP",
    wheel = "ASK HIM ABOUT A LAMP",
    two = "TELL AGDA AND THE VICAR",
    goodnight = "TELL AGDA",
    blessing = "TELL THE VICAR"
  },

  -- WHERE SHOULD I GO?, where naming a village is not enough. GO is "Go north. Not far."
  hints = {
    letters = function(go) return "Seven letters, and you have one? Then I would ask the man who had it last. " .. go end,
    bowls = function(go) return "Whoever has had a letter talks about the party. Ask them how it was. " .. go end,
    ate = function(go) return "Seven bowls, and now he takes no soup? Ask Halvard. He knows something about that cod, too. " .. go end,
    cook = function(go) return "The cook in Grytholmen ought to hear that. All seven bowls of it. " .. go end,
    laugh = function(go) return "Have you something to tell Ingrid, in Nordvåg? Tell her gently. Stand near your boat. " .. go end,
    margin = function(go) return "Ragna in Fiskevær has a line in her book that she does not like. She ought to hear this. " .. go end,
    allowed = function(go) return "Has anybody told Halvard? He sits there in Skjærvik, and knows only the beginning. " .. go end,
    lamp = function(go) return "Agda in Havnholmen has something to say about her lamp. She always stops before she gets to it. " .. go end,
    wheel = function(go) return "Only one man knows what he saw that evening. He is in Gjestehavn, and people do not like to ask. " .. go end,
    goodnight = function(go) return "Agda ought to hear about that. She is in Havnholmen, waving her lamp. " .. go end,
    blessing = function(go) return "The vicar in Kirkevik has wondered about that wheel for a long time. " .. go end,
    -- Nowhere: this is as far as it goes by itself.
    ready = function() return "The chairs are out, and we all have boats. It is only that nobody likes to go first. Somebody ought to ring a bell." end
  },

  -- What Pip says on the way in, by link and place.
  pip = {
    letters = { SILDVIK = "He is looking at the rod. The rod is looking at him." },
    read = {
      SALTVIKA = "A letter for Tore. If he sends it back, we leave quickly.",
      HAVNHOLMEN = "A letter for Agda. She has seen us. She sees everybody.",
      KIRKEVIK = "A letter for the vicar. Not from the bishop. Break it gently.",
      ["NORDVÅG"] = "A letter for Ingrid. Give it to her, and step back.",
      GRYTHOLMEN = "A letter for the cook. Keep it out of the pot.",
      ["SKJÆRVIK"] = "A letter for Halvard. Do not ask him if he is glad.",
      ["FISKEVÆR"] = "A letter for Ragna. She will want to weigh it."
    },
    ate = { ["SKJÆRVIK"] = "He can see us coming. He is sitting very still." },
    cook = { GRYTHOLMEN = "Say it slowly. And stand between him and the ladle." },
    laugh = { ["NORDVÅG"] = "You tell her. I will keep the engine running." },
    margin = { ["FISKEVÆR"] = "Good news for a book. That does not happen often." },
    allowed = { ["SKJÆRVIK"] = "Halvard nodded twice. Something must have happened." },
    lamp = { HAVNHOLMEN = "The lamp again. In the daytime. I have wondered about that." },
    wheel = { GJESTEHAVN = "The harbour master is waving. With both hands." },
    goodnight = { HAVNHOLMEN = "She is holding the lamp up. It must be heavy by now." },
    blessing = { KIRKEVIK = "Keep both hands on the wheel, skipper. The vicar is looking." }
  },

  asleep = "Sh. The lamp is off. So is she.",

  -- Said once, on a call after a link has been closed. The last one that fits is said, and those
  -- before it never.
  greetings = {
    { "letters", HOST, "You have all seven? ...No, do not give them to me. They are not to me. Are the stamps still straight?" },
    { "delivered", HOST, "There is a chair on the quay in Nordvåg. I can see it from here. I do not say anything. I only say that it is a chair." },
    { "delivered", ROD, "All seven? ...And did they ask who had them? ...No. Do not say. It is for me to tell them. I have only to find the beginning." },
    { "laugh", "GRYTHOLMEN", "She laughed? ...How? Loudly? With her head back? ...Sit down. There is soup. There is always soup." },
    { "laugh", "SALTVIKA", "They say that Ingrid has laughed. One could hear it out at sea. The fish thought that it was a ferry." },
    { "goodnight", "HAVNHOLMEN", "What? ...Oh, it is you. I was not asleep. I was resting the lamp." },
    { "blessing", "KIRKEVIK", "I have blessed two buckets, a net and the road since you left. One gets into the way of it." },
    { "margin", "FISKEVÆR", "I have gone through the whole book. That was the only one. I had almost hoped that there would be another." },
    { "ready", HOST, "Well? ...That is what my wife says. I thought that I would try it." },
    { "ready", ROD, "I know how to say it now. It is quite short. I have only to go there, and then say it. The first part is the difficult one." }
  },

  -- WHERE SHOULD I GO?, asked in the very place.
  here = "Nowhere. You are already in the right place. That does not happen to everybody."
}
