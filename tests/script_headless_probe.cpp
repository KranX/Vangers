#include "script/game_data.h"
#include "script/gameplay_hooks.h"
#include "script/headless_world.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <iostream>
#include <string>

extern "C" {
#include <lua.h>
}

namespace {

void PrintUsage() {
	std::cerr << "Usage: script_headless_probe --data-dir <directory> [--scripts <directory>] "
				 "[--ticks <count>]\n";
	std::cerr << "  The directory must contain item.prm, car.prm, worlds.prm and price.prm;\n";
	std::cerr << "  escaves.prm, spots.prm and bunches.prm are used when present.\n";
}

bool SetHeadlessConfig(
	vangers::script::ScriptEngine &engine,
	const std::string &town,
	const std::string &item,
	int count
) {
	lua_State *L = engine.LuaState();
	if (L == nullptr) {
		return false;
	}
	lua_getglobal(L, "vangers");
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		return false;
	}
	lua_newtable(L);
	lua_pushlstring(L, town.data(), town.size());
	lua_setfield(L, -2, "town");
	lua_pushlstring(L, item.data(), item.size());
	lua_setfield(L, -2, "item");
	lua_pushinteger(L, count);
	lua_setfield(L, -2, "count");
	lua_setfield(L, -2, "headless");
	lua_pop(L, 1);
	return true;
}

} // namespace

int main(int argc, char **argv) {
	std::string data_directory;
	std::string scripts_directory = "scripts";
	int ticks = 3;

	for (int i = 1; i < argc; ++i) {
		const std::string argument = argv[i];
		if (argument == "--data-dir" && i + 1 < argc) {
			data_directory = argv[++i];
		} else if (argument == "--scripts" && i + 1 < argc) {
			scripts_directory = argv[++i];
		} else if (argument == "--ticks" && i + 1 < argc) {
			ticks = std::stoi(argv[++i]);
		} else if (argument == "--help" || argument == "-h") {
			PrintUsage();
			return 0;
		} else {
			PrintUsage();
			return 2;
		}
	}

	if (data_directory.empty() || ticks < 1) {
		PrintUsage();
		return 2;
	}

	using namespace vangers::script;

	GameData data;
	std::string error;
	if (!data.LoadDirectory(data_directory, &error)) {
		std::cerr << "data load failed: " << error << '\n';
		return 1;
	}

	std::string shop_town;
	std::string shop_item;
	std::string shop_world;
	int shop_buy = 0;
	for (const auto &town : data.Prices()) {
		for (const auto &item : town.second) {
			if (item.second.buy <= 0) {
				continue;
			}
			const ItemDefinition *definition = data.FindItem(item.first);
			if (definition == nullptr || definition->count < 2) {
				continue;
			}
			if (shop_town.empty() || town.first < shop_town ||
				(town.first == shop_town && item.first < shop_item)) {
				shop_town = town.first;
				shop_item = item.first;
				shop_buy = item.second.buy;
				const TownDefinition *town_definition = data.FindTown(shop_town);
				shop_world =
					town_definition != nullptr
						? town_definition->world
						: (data.Worlds().empty() ? std::string() : data.Worlds().front().name);
			}
		}
	}
	if (shop_buy <= 0) {
		std::cerr << "no priced item with stock for two purchases found\n";
		return 1;
	}

	ScriptEngine engine;
	if (!engine.Initialize(&error) || !data.RegisterLua(engine, &error)) {
		std::cerr << "script data init failed: " << error << '\n';
		return 1;
	}

	HeadlessWorld world(data);
	if (!world.RegisterLua(engine, &error)) {
		std::cerr << "simulation registration failed: " << error << '\n';
		return 1;
	}

	if (!SetHeadlessConfig(engine, shop_town, shop_item, 2)) {
		std::cerr << "headless config failed\n";
		return 1;
	}

	ScriptHost host(engine, scripts_directory);
	if (!host.Load("headless/scenario.lua", &error)) {
		std::cerr << "scenario load failed: " << error << '\n';
		return 1;
	}

	const EntityHandle buyer = world.Spawn("Buyer", "buyer", 0, 0, 10, shop_buy * 2, shop_world);
	const EntityHandle npc = world.Spawn("Npc", "npc", 0, 0, 100, 0, shop_world);

	LuaGameplayHooks hooks(engine);
	for (int tick = 1; tick <= ticks; ++tick) {
		if (!world.Tick(hooks, static_cast<std::uint64_t>(tick), &error)) {
			std::cerr << "tick " << tick << " failed: " << error << '\n';
			return 1;
		}
	}

	const HeadlessEntity *buyer_state = world.Get(buyer);
	const HeadlessEntity *npc_state = world.Get(npc);
	const int buyer_inventory =
		buyer_state != nullptr ? buyer_state->inventory.Count(shop_item) : -1;
	std::cout << "shop: " << shop_world << '/' << shop_town << '/' << shop_item
			  << " buy=" << shop_buy << '\n';
	std::cout << "buyer credits=" << (buyer_state != nullptr ? buyer_state->credits : -1)
			  << " inventory=" << buyer_inventory << '\n';
	const vangers::core::Shop *shop = world.FindShop(shop_town);
	const vangers::core::ShopItem *shop_item_state =
		shop != nullptr ? shop->FindItem(shop_item) : nullptr;
	std::cout << "shop stock=" << (shop_item_state != nullptr ? shop_item_state->stock : -1)
			  << '\n';
	std::cout << "npc x=" << (npc_state != nullptr ? npc_state->x : -1) << '\n';

	std::string save;
	if (!world.Save(&save, &error)) {
		std::cerr << "save failed: " << error << '\n';
		return 1;
	}
	HeadlessWorld restored(data);
	if (!restored.Load(save, &error) || restored.Get(buyer) == nullptr ||
		restored.Get(npc) == nullptr) {
		std::cerr << "restore failed: " << error << '\n';
		return 1;
	}

	std::cout << "headless: OK\n";
	engine.Shutdown();
	return 0;
}
