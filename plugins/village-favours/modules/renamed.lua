-- The villages got Norwegian names after some players had friends there. NAMES are the old and the
-- new ones; the result is a copy of a kept STATE with the new, in its keys and in every sentence.
local names = {
  SALTVIK = "SALTVIKA", HAMNHOLM = "HAVNHOLMEN", KYRKVIK = "KIRKEVIK", NORDVAG = "NORDVÅG",
  GRYTHOLM = "GRYTHOLMEN", SKARVIK = "SKJÆRVIK", GASTHAMN = "GJESTEHAVN", FISKELAGE = "FISKEVÆR",
  BATVIK = "BÅTVIK", SEGELHAMN = "SEILHAVN", LUGNVIK = "LUNVIK", ROSHAMN = "ROSHAVN",
  KALVHAMN = "KALVHAVN", SILLVIK = "SILDVIK", LANGHAMN = "LANGHAVN", BADHUS = "BADEHUS",
  SJOBOD = "SJØBOD", VIKEN = "VIKA", BRYGGAN = "BRYGGA", SNACKVIK = "SNEKKEVIK",
  HAMNVIK = "HAVNVIK", BERGSHAMN = "BERGSHAVN", BATHUS = "BÅTHUS"
}

-- "NORDVÅG" as "Nordvåg". The capitals of Å, Æ and Ø are 195 and then 32 less than the small ones.
local function shown(name)
  local small = name:sub(1, 1) .. name:sub(2):lower()
  local out = {}
  for i = 1, #small do
    local b = small:byte(i)
    out[i] = string.char(i > 2 and small:byte(i - 1) == 195 and b < 160 and b + 32 or b)
  end
  return table.concat(out)
end

local new = {}
for a, b in pairs(names) do new[a], new[shown(a)] = b, shown(b) end

local function sentence(text)
  local out, from = {}, 1
  for i = 1, #text + 1 do
    local b = text:byte(i) or 32
    if not (b >= 65 and b <= 90 or b >= 97 and b <= 122 or b >= 128) then
      local word = text:sub(from, i - 1)
      out[#out + 1] = (new[word] or word) .. text:sub(i, i)
      from = i + 1
    end
  end
  return table.concat(out)
end

local function renamed(value)
  if type(value) == "string" then return sentence(value) end
  if type(value) ~= "table" then return value end
  local out = {}
  for k, v in pairs(value) do out[renamed(k)] = renamed(v) end
  return out
end

return { shown = shown, state = renamed }
