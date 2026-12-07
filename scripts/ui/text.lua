-- Default UI text catalog for the TOML/Lua screens. The renderer asks this
-- catalog for every label, so a missing key is an error instead of a blank
-- button. Packs can merge another catalog through vangers.ui.text.
--
-- Catalogs are authored as UTF-8. The C++ renderer converts labels to the
-- legacy CP866 single-byte encoding before measuring and drawing them.
vangers.ui = vangers.ui or {}

vangers.require("data/text")
local text = vangers.text

local en = {
	["menu.title"] = "VANGERS",
	["menu.new_game"] = "NEW GAME",
	["menu.load_game"] = "LOAD GAME",
	["menu.settings"] = "OPTIONS",
	["menu.multiplayer"] = "MULTIPLAYER",
	["menu.credits"] = "CREDITS",
	["menu.quit"] = "EXIT",

	["load.title"] = "Load Game",
	["load.slots"] = "Slots",
	["load.empty"] = "Empty slot",
	["load.unnamed"] = "Unnamed save",
	["load.back"] = "Back",
	["load.main_menu"] = "MAIN MENU",

	["options.title"] = "Options",
	["options.graphics"] = "GRAPHICS",
	["options.sound"] = "SOUND",
	["options.controls"] = "CONTROLS",
	["options.main_menu"] = "MAIN MENU",

	["graphics.title"] = "Graphics Options",
	["graphics.tips"] = "TIPS:",
	["graphics.screen"] = "SCREEN:",
	["graphics.fps"] = "FPS:",
	["graphics.deform"] = "DEFORMABLE LANDSCAPE:",
	["graphics.keep"] = "KEEP ALL TERRAIN CHANGES:",
	["graphics.fullscreen"] = "FULL SCREEN:",
	["graphics.on"] = "ON",
	["graphics.off"] = "OFF",
	["graphics.res_800"] = "800x600",
	["graphics.res_hd"] = "1280x720",
	["graphics.fps20"] = "20",
	["graphics.fps60"] = "60",
	["graphics.back"] = "BACK",

	["sound.title"] = "Sound Options",
	["sound.effects"] = "SOUND EFFECTS",
	["sound.music"] = "MUSIC",
	["sound.panning"] = "EFFECTS PANNING",
	["sound.engine"] = "ENGINE NOISE",
	["sound.background"] = "BACKGROUND SOUND",
	["sound.sound_volume"] = "SOUND VOLUME",
	["sound.music_volume"] = "MUSIC VOLUME",
	["sound.on"] = "ON",
	["sound.off"] = "OFF",
	["sound.back"] = "BACK",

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
}

local ru = {
	["menu.title"] = "VANGERS",
	["menu.new_game"] = "НОВАЯ ИГРА",
	["menu.load_game"] = "ПРОДОЛЖИТЬ ИГРУ",
	["menu.settings"] = "НАСТРОЙКИ",
	["menu.multiplayer"] = "СЕТЕВАЯ ИГРА",
	["menu.credits"] = "АВТОРЫ",
	["menu.quit"] = "ВЫХОД",

	["load.title"] = "Загрузка игры",
	["load.slots"] = "Слоты",
	["load.empty"] = "Пустой слот",
	["load.unnamed"] = "Без названия",
	["load.back"] = "Назад",
	["load.main_menu"] = "ГЛАВНОЕ МЕНЮ",

	["options.title"] = "Настройки",
	["options.graphics"] = "ГРАФИКА",
	["options.sound"] = "ЗВУК",
	["options.controls"] = "УПРАВЛЕНИЕ",
	["options.main_menu"] = "ГЛАВНОЕ МЕНЮ",

	["graphics.title"] = "Настройка графики",
	["graphics.tips"] = "ПОДСКАЗКИ:",
	["graphics.screen"] = "ЭКРАН:",
	["graphics.fps"] = "FPS:",
	["graphics.deform"] = "ИЗМЕНЯЕМЫЙ ЛАНДШАФТ:",
	["graphics.keep"] = "СОХРАНЯТЬ ЛАНДШАФТ:",
	["graphics.fullscreen"] = "ПОЛНЫЙ ЭКРАН:",
	["graphics.on"] = "ДА",
	["graphics.off"] = "НЕТ",
	["graphics.res_800"] = "800x600",
	["graphics.res_hd"] = "1280x720",
	["graphics.fps20"] = "20",
	["graphics.fps60"] = "60",
	["graphics.back"] = "НАЗАД",

	["sound.title"] = "Настройка звука",
	["sound.effects"] = "ЗВУКОВЫЕ ЭФФЕКТЫ",
	["sound.music"] = "МУЗЫКА",
	["sound.panning"] = "ЭФФЕКТ ПАНОРАМЫ",
	["sound.engine"] = "РАБОТА ДВИГАТЕЛЯ",
	["sound.background"] = "ФОНОВЫЕ ЗВУКИ",
	["sound.sound_volume"] = "ГРОМКОСТЬ ЗВУКА",
	["sound.music_volume"] = "ГРОМКОСТЬ МУЗЫКИ",
	["sound.on"] = "ДА",
	["sound.off"] = "НЕТ",
	["sound.back"] = "НАЗАД",

	["settings.title"] = "Настройки",
	["settings.music"] = "Музыка",
	["settings.sound"] = "Звук",
	["settings.fullscreen"] = "Полный экран",
	["settings.language"] = "Язык",
	["settings.back"] = "Назад",

	["dialog.speaker"] = "Собеседник",
	["dialog.phrase"] = "Фраза",
	["dialog.answers"] = "Ответы",
	["dialog.accept"] = "Принять",
	["dialog.decline"] = "Отказаться",

	["escave.title"] = "Эскейв",
	["escave.mechs"] = "Мехи",
	["escave.buy"] = "Купить",
	["escave.sell"] = "Продать",
	["escave.leave"] = "Выйти",

	["inventory.title"] = "Инвентарь",
	["inventory.items"] = "Предметы",
	["inventory.drop"] = "Выбросить",
	["inventory.use"] = "Использовать",
	["inventory.back"] = "Назад",

	["parameters.title"] = "Параметры",
	["parameters.armor"] = "Броня",
	["parameters.energy"] = "Энергия",
	["parameters.oxygen"] = "Кислород",
	["parameters.credits"] = "Кредиты",
	["parameters.back"] = "Назад",

	["quests.title"] = "Задания",
	["quests.active"] = "Активные",
	["quests.accept"] = "Принять",
	["quests.complete"] = "Завершить",
	["quests.back"] = "Назад",

	["results.title"] = "Результаты",
	["results.summary"] = "Итоги",
	["results.continue"] = "Продолжить",
	["results.menu"] = "Меню",

	["shop.title"] = "Магазин",
	["shop.goods"] = "Товары",
	["shop.owned"] = "Куплено",
	["shop.buy"] = "Купить",
	["shop.sell"] = "Продать",
	["shop.leave"] = "Выйти",
}

local catalogs = {
	en = en,
	ru = ru,
}

local catalog = text.new("en", en)
catalog.catalogs = catalogs

-- Switches the shared catalog in place. Unknown languages fall back to
-- English so the menu keeps working on builds without a localization.
function catalog.select(language)
	local code = type(language) == "string" and language:lower() or "en"
	if catalogs[code] == nil then
		code = "en"
	end
	text.select(catalog, code, catalogs)
	return catalog.language
end

catalog.select("en")

vangers.ui.text = catalog
return catalog
