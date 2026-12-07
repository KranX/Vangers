-- Default UI text catalog for the TOML/Lua screens. The renderer asks this
-- catalog for every label, so a missing key is an error instead of a blank
-- button. Packs can merge another catalog through vangers.ui.text.
vangers.ui = vangers.ui or {}

vangers.require("data/text")
local text = vangers.text

local catalog = text.new("en", {
	["menu.title"] = "VANGERS",
	["menu.new_game"] = "New Game",
	["menu.load_game"] = "Load Game",
	["menu.settings"] = "Options",
	["menu.multiplayer"] = "Multiplayer",
	["menu.credits"] = "Credits",
	["menu.quit"] = "Exit",

	["load.title"] = "Load Game",
	["load.slots"] = "Slots",
	["load.back"] = "Back",
	["load.main_menu"] = "MAIN MENU",

	["options.title"] = "Options",
	["options.graphics"] = "GRAPHICS",
	["options.sound"] = "SOUND",
	["options.controls"] = "CONTROLS",
	["options.main_menu"] = "MAIN MENU",

	["settings.title"] = "Settings",
	["settings.music"] = "Music",
	["settings.sound"] = "Sound",
	["settings.fullscreen"] = "Fullscreen",
	["settings.language"] = "Language",
	["settings.back"] = "Back",

	["dialog.speaker"] = "Speaker",
	["dialog.phrase"] = "Phrase",
	["dialog.answers"] = "Answers",
	["dialog.accept"] = "Accept",
	["dialog.decline"] = "Decline",

	["escave.title"] = "Escave",
	["escave.mechs"] = "Mechs",
	["escave.buy"] = "Buy",
	["escave.sell"] = "Sell",
	["escave.leave"] = "Leave",

	["inventory.title"] = "Inventory",
	["inventory.items"] = "Items",
	["inventory.drop"] = "Drop",
	["inventory.use"] = "Use",
	["inventory.back"] = "Back",

	["parameters.title"] = "Parameters",
	["parameters.armor"] = "Armor",
	["parameters.energy"] = "Energy",
	["parameters.oxygen"] = "Oxygen",
	["parameters.credits"] = "Credits",
	["parameters.back"] = "Back",

	["quests.title"] = "Quests",
	["quests.active"] = "Active",
	["quests.accept"] = "Accept",
	["quests.complete"] = "Complete",
	["quests.back"] = "Back",

	["results.title"] = "Results",
	["results.summary"] = "Summary",
	["results.continue"] = "Continue",
	["results.menu"] = "Menu",

	["shop.title"] = "Shop",
	["shop.goods"] = "Goods",
	["shop.owned"] = "Owned",
	["shop.buy"] = "Buy",
	["shop.sell"] = "Sell",
	["shop.leave"] = "Leave",
})

vangers.ui.text = catalog
return catalog
