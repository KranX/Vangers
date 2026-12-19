// Keep _ROAD_ and the uvsTarget layout identical to univang.cpp/mechos.cpp.
#include "../global.h"
#include "lang.h"

#include "live_bridge.h"

#include "../actint/credits.h"
#include "../core/script_paths.h"
#include "../core/scripting_config.h"
#include "../core/tabutask_names.h"
#include "../script/live_save.h"
#include "../script/live_session.h"
#include "../network_live.h"
#include "../script/lua_runtime.h"
#include "../script/ui_model.h"
#include "../units/live_intents.h"
#include "../units/scripted_world_object.h"

#include "xtcore.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "live_commands.h"
#include "live_content.h"
#include "live_orders.h"
#include "units/uvsapi.h"
#include "univang.h"

extern uvsElement *ETail;
extern uvsTabuTaskType **TabuTable;
extern int MAX_TABUTASK;
extern listElem *EscaveTail;
extern listElem *SpotTail;
extern listElem *TabuTaskTypeTail;
extern int __internal_argc;
extern char **__internal_argv;
int ActInt_to_Item(int type);
void uvsChangeTabuTask(int type, int status);
void uvsLiveScriptedWorldTouch(int kind, std::uint32_t id, int object_id, int x, int y, int z);
void uvsLiveScriptedDeviceEvent(
	int event,
	const char *type,
	std::uint32_t id,
	int owner_id,
	int slot,
	int ammo,
	int cooldown
);

namespace {

std::unique_ptr<vangers::script::LiveScriptSession> session;
// Set by a save load. The old session stays alive until the next tick so
// ItemD.Init() can still rebuild scripted device prototypes from its type
// catalog; the tick then recreates the session and loads the pending state.
bool session_needs_reload = false;

void LiveKeyEvent(int scancode, bool down, bool repeat) {
	if (session == nullptr || !session->IsInitialized()) {
		return;
	}
	const char *name = SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode));
	session->QueueInputKey(scancode, name != nullptr ? name : "", down, repeat);
}
std::unordered_map<const uvsVanger *, std::uint32_t> actor_ids;
std::unordered_map<std::uint32_t, uvsVanger *> actors_by_id;
std::unordered_set<const uvsVanger *> seen_actors;
std::uint32_t next_actor_id = 1;
int command_error_count = 0;
int tabutask_error_count = 0;
bool disabled = false;
std::string pending_script_state;
bool has_pending_script_state = false;

constexpr std::size_t kMaxPendingTabutaskEvents = 128;
std::vector<vangers::script::TabutaskEvent> pending_tabutask_events;
std::size_t dropped_tabutask_events = 0;

vangers::script::TabutaskState SnapshotTabutask(int index) {
	using vangers::script::TabutaskState;
	TabutaskState state;
	if (TabuTable == nullptr || index < 0 || index >= MAX_TABUTASK || TabuTable[index] == nullptr) {
		return state;
	}
	const uvsTabuTaskType *task = TabuTable[index];
	state.id = index;
	state.work_id = task->work_on_target;
	const char *short_work = vangers::core::TabutaskWorkName(task->work_on_target);
	if (short_work != nullptr) {
		state.work_name = short_work;
		state.work = "base:tabutask/";
		state.work += state.work_name;
	} else if (session != nullptr) {
		const char *custom_work = session->Data().FindTabutaskWorkName(task->work_on_target);
		if (custom_work != nullptr) {
			state.work = custom_work;
			const std::string_view canonical(custom_work);
			const std::size_t slash = canonical.find_last_of('/');
			state.work_name.assign(
				slash == std::string_view::npos ? canonical : canonical.substr(slash + 1)
			);
		}
	}
	state.target_id = task->target;
	const char *short_target = vangers::core::TabutaskTargetName(task->target);
	if (short_target != nullptr) {
		state.target = short_target;
	}
	state.status = task->status;
	state.cycle = task->cycle;
	state.luck = task->luck;
	state.param = task->param;
	state.world = task->Pworld != nullptr ? task->Pworld->gIndex : -1;
	int count = task->item_number;
	if (count < 0) {
		count = 0;
	}
	if (count > 4) {
		count = 4;
	}
	if (count > 0 && task->real_count != nullptr && task->item_count != nullptr) {
		state.real_counts.reserve(static_cast<std::size_t>(count));
		state.required_counts.reserve(static_cast<std::size_t>(count));
		for (int item = 0; item < count; ++item) {
			state.real_counts.push_back(task->real_count[item]);
			state.required_counts.push_back(task->item_count[item]);
		}
	}
	return state;
}

bool QueueTabutaskEvent(int kind, int index, int resolution) {
	using vangers::script::TabutaskEvent;
	using vangers::script::TabutaskEventType;
	if (disabled || session == nullptr || !session->IsInitialized()) {
		return false;
	}
	TabutaskEventType type = TabutaskEventType::Activate;
	switch (kind) {
	case UVS_LIVE_TABUTASK_ACTIVATE:
		type = TabutaskEventType::Activate;
		break;
	case UVS_LIVE_TABUTASK_RESOLVE:
		type = TabutaskEventType::Resolve;
		break;
	case UVS_LIVE_TABUTASK_ERASE:
		type = TabutaskEventType::Erase;
		break;
	case UVS_LIVE_TABUTASK_CYCLE:
		type = TabutaskEventType::Cycle;
		break;
	default:
		return false;
	}
	if (pending_tabutask_events.size() >= kMaxPendingTabutaskEvents) {
		++dropped_tabutask_events;
		return false;
	}
	TabutaskEvent event;
	event.type = type;
	event.task = SnapshotTabutask(index);
	event.resolution = resolution;
	if (event.task.id < 0) {
		return false;
	}
	pending_tabutask_events.push_back(std::move(event));
	return true;
}

void ApplyTabutaskCompletions() {
	if (disabled || session == nullptr || !session->IsInitialized() ||
		!session->CommandApplicationEnabled()) {
		return;
	}
	if (vangers::legacy::gamer() == nullptr || TabuTable == nullptr) {
		return;
	}
	for (int index : session->CompletedTabutasks()) {
		if (index < 0 || index >= MAX_TABUTASK || TabuTable[index] == nullptr) {
			continue;
		}
		uvsTabuTaskType *task = TabuTable[index];
		if (task->status != UVS_TABUTASK_STATUS::ACTIVE) {
			continue;
		}
		uvsChangeTabuTask(index, UVS_TABUTASK_STATUS::GOOD);
		uvsChangeTownTabuTask(index);
		task->status = UVS_TABUTASK_STATUS::OK;
	}
}

const vangers::core::ScriptingConfig &ScriptingConfig() {
	static vangers::core::ScriptingConfig config;
	static bool loaded = false;
	if (!loaded) {
		loaded = true;
		std::string error;
		if (!vangers::core::LoadScriptingConfig(
				__internal_argc, __internal_argv, &config, &error
			)) {
			std::cerr << "scripting config error: " << error << '\n';
			config.mode = vangers::core::ScriptingMode::Off;
			config.domains.clear();
		}
	}
	return config;
}

bool LiveScriptingEnabled() {
	return ScriptingConfig().mode != vangers::core::ScriptingMode::Off;
}

std::uint32_t ActorId(const uvsVanger *vanger) {
	const auto found = actor_ids.find(vanger);
	if (found != actor_ids.end()) {
		return found->second;
	}
	const std::uint32_t id = next_actor_id++;
	actor_ids.emplace(vanger, id);
	return id;
}

void CollectInventory(const uvsVanger *vanger, vangers::core::ActorState *actor) {
	if (vangers::legacy::item_table() == nullptr) {
		return;
	}
	for (listElem *element = vanger->Pitem; element != nullptr; element = element->next) {
		const uvsItem *item = static_cast<const uvsItem *>(element);
		if (item->type < 0 || item->type >= vangers::legacy::max_item_type() || vangers::legacy::item_table()[item->type] == nullptr ||
			vangers::legacy::item_table()[item->type]->name == nullptr) {
			continue;
		}
		const std::string name = vangers::legacy::item_table()[item->type]->name;
		actor->inventory.Add(name, 1);
		actor->items.push_back(vangers::core::ItemInstance{name, item->param1, item->param2});
	}
}

void CollectActIntInventory(uvsActInt *head, vangers::core::ActorState *actor) {
	if (vangers::legacy::item_table() == nullptr) {
		return;
	}
	for (uvsActInt *entry = head; entry != nullptr; entry = static_cast<uvsActInt *>(entry->next)) {
		const int type = ActInt_to_Item(entry->type);
		if (type < 0 || type >= vangers::legacy::max_item_type() || vangers::legacy::item_table()[type] == nullptr ||
			vangers::legacy::item_table()[type]->name == nullptr) {
			continue;
		}
		const std::string name = vangers::legacy::item_table()[type]->name;
		actor->inventory.Add(name, 1);
		actor->items.push_back(vangers::core::ItemInstance{name, entry->param1, entry->param2});
	}
}

void ApplyUnitState(const uvsLiveUnitState *state, vangers::core::ActorState *actor) {
	if (state == nullptr) {
		return;
	}
	actor->has_unit = state->has_unit;
	actor->armor = state->armor;
	actor->max_armor = state->max_armor;
	actor->energy = state->energy;
	actor->max_energy = state->max_energy;
	actor->oxygen = state->oxygen;
	actor->max_oxygen = state->max_oxygen;
	actor->volume = state->volume;
	actor->max_volume = state->max_volume;
	actor->angle = state->angle;
}

vangers::core::ActorState MakeActor(
	const uvsVanger *vanger,
	const std::unordered_map<const uvsVanger *, uvsLiveUnitState> &unit_states
) {
	vangers::core::ActorState actor;
	actor.id = ActorId(vanger);
	actor.name = "vanger";

	const bool shop_mode = vanger == vangers::legacy::gamer() && vangers::uvs::ShopSessionActive();
	int mech_type = -1;
	if (shop_mode) {
		mech_type = vangers::uvs::PlayerMechType();
	} else if (vanger->Pmechos != nullptr) {
		mech_type = vanger->Pmechos->type;
	}
	if (mech_type >= 0 && mech_type < vangers::legacy::max_mechos_type() && vangers::legacy::mechos_table() != nullptr &&
		vangers::legacy::mechos_table()[mech_type] != nullptr && vangers::legacy::mechos_table()[mech_type]->name != nullptr) {
		actor.name = vangers::legacy::mechos_table()[mech_type]->name;
	}
	actor.mech_type = mech_type;

	actor.kind = vanger == vangers::legacy::gamer() ? "player" : "vanger";
	if (vanger->Pworld != nullptr && vanger->Pworld->name != nullptr) {
		actor.world = vanger->Pworld->name;
	}
	if (vanger->Pescave != nullptr && vanger->Pescave->name != nullptr) {
		actor.town = vanger->Pescave->name;
	} else if (vanger->Pspot != nullptr && vanger->Pspot->name != nullptr) {
		actor.town = vanger->Pspot->name;
	}
	actor.x = vanger->pos_x;
	actor.y = vanger->pos_y;
	actor.credits = vanger == vangers::legacy::gamer() ? aciGetCurCredits() : 0;
	const auto unit_state = unit_states.find(vanger);
	ApplyUnitState(unit_state != unit_states.end() ? &unit_state->second : nullptr, &actor);
	if (mech_type >= 0 && mech_type < vangers::legacy::max_mechos_type() && vangers::legacy::mechos_table() != nullptr &&
		vangers::legacy::mechos_table()[mech_type] != nullptr) {
		const uvsMechosType *mech = vangers::legacy::mechos_table()[mech_type];
		if (actor.max_armor == 0) {
			actor.max_armor = mech->MaxArmor;
		}
		if (actor.max_energy == 0) {
			actor.max_energy = mech->MaxEnergy;
		}
		if (actor.max_oxygen == 0) {
			actor.max_oxygen = mech->MaxOxigen;
		}
	}
	if (shop_mode) {
		CollectActIntInventory(vangers::legacy::g_gamer(), &actor);
	} else {
		CollectInventory(vanger, &actor);
	}
	seen_actors.insert(vanger);
	return actor;
}

std::vector<vangers::core::ActorState> CollectActors() {
	std::vector<vangers::core::ActorState> actors;
	seen_actors.clear();
	actors_by_id.clear();

	std::unordered_map<const uvsVanger *, uvsLiveUnitState> unit_states;
	uvsLiveCollectUnitStates(&unit_states);

	for (uvsElement *element = ETail; element != nullptr; element = element->enext) {
		if (element->type != UVS_OBJECT::VANGER) {
			continue;
		}
		uvsVanger *vanger = static_cast<uvsVanger *>(element);
		if (seen_actors.find(vanger) != seen_actors.end()) {
			continue;
		}
		vangers::core::ActorState actor = MakeActor(vanger, unit_states);
		actors_by_id[actor.id] = vanger;
		actors.push_back(std::move(actor));
	}
	if (vangers::legacy::gamer() != nullptr && seen_actors.find(vangers::legacy::gamer()) == seen_actors.end()) {
		vangers::core::ActorState actor = MakeActor(vangers::legacy::gamer(), unit_states);
		actors_by_id[actor.id] = vangers::legacy::gamer();
		actors.push_back(std::move(actor));
	}

	for (auto it = actor_ids.begin(); it != actor_ids.end();) {
		if (seen_actors.find(it->first) == seen_actors.end()) {
			it = actor_ids.erase(it);
		} else {
			++it;
		}
	}
	return actors;
}

vangers::script::LiveShop CollectShop() {
	vangers::script::LiveShop shop;
	if (vangers::legacy::gamer() == nullptr || !vangers::uvs::ShopSessionActive()) {
		return shop;
	}

	shop.open = true;
	if (vangers::legacy::gamer()->Pescave != nullptr && vangers::legacy::gamer()->Pescave->name != nullptr) {
		shop.town = vangers::legacy::gamer()->Pescave->name;
		if (vangers::legacy::gamer()->Pescave->Pbunch != nullptr) {
			shop.stage = vangers::legacy::gamer()->Pescave->Pbunch->currentStage;
		}
	} else if (vangers::legacy::gamer()->Pspot != nullptr && vangers::legacy::gamer()->Pspot->name != nullptr) {
		shop.town = vangers::legacy::gamer()->Pspot->name;
		if (vangers::legacy::gamer()->Pspot->Pworld != nullptr && vangers::legacy::gamer()->Pspot->Pworld->escTmax > 0 &&
			vangers::legacy::gamer()->Pspot->Pworld->escT != nullptr && vangers::legacy::gamer()->Pspot->Pworld->escT[0] != nullptr &&
			vangers::legacy::gamer()->Pspot->Pworld->escT[0]->Pbunch != nullptr) {
			shop.stage = vangers::legacy::gamer()->Pspot->Pworld->escT[0]->Pbunch->currentStage;
		}
	}

	if (vangers::legacy::item_table() == nullptr) {
		return shop;
	}
	std::unordered_map<std::string, int> item_counts;
	for (uvsActInt *entry = vangers::legacy::g_item(); entry != nullptr;
		entry = static_cast<uvsActInt *>(entry->next)) {
		const int type = ActInt_to_Item(entry->type);
		if (type < 0 || type >= vangers::legacy::max_item_type() || vangers::legacy::item_table()[type] == nullptr ||
			vangers::legacy::item_table()[type]->name == nullptr) {
			continue;
		}
		shop.items.push_back(
			vangers::script::LiveShopItem{
				vangers::legacy::item_table()[type]->name,
				entry->price,
				entry->sell_price,
				entry->param1,
				entry->param2,
			}
		);
		++item_counts[vangers::legacy::item_table()[type]->name];
	}
	for (vangers::script::LiveShopItem &item : shop.items) {
		const auto found = item_counts.find(item.name);
		item.stock = found != item_counts.end() ? found->second : 1;
	}

	auto collect_mechs = [&shop](uvsActInt *head, bool owned) {
		bool first = true;
		int slot = 0;
		for (uvsActInt *entry = head; entry != nullptr;
			entry = static_cast<uvsActInt *>(entry->next)) {
			const char *name = vangers::uvs::PreparedMechName(entry->type);
			if (name == nullptr) {
				continue;
			}
			vangers::script::LiveShopMech mech;
			mech.name = name;
			mech.type = entry->type;
			mech.price = entry->price;
			mech.sell_price = entry->sell_price;
			mech.variant = vangers::uvs::PreparedMechVariant(entry->type);
			mech.param1 = entry->param1;
			mech.param2 = entry->param2;
			mech.current = owned && first;
			mech.slot = slot++;
			first = false;
			if (owned) {
				shop.owned_mechs.push_back(std::move(mech));
			} else {
				shop.mechs.push_back(std::move(mech));
			}
		}
	};
	collect_mechs(vangers::legacy::g_mechos(), false);
	collect_mechs(vangers::legacy::g_gamer_mechos(), true);

	auto fill_stock = [](std::vector<vangers::script::LiveShopMech> &mechs) {
		std::unordered_map<std::string, int> counts;
		for (const vangers::script::LiveShopMech &mech : mechs) {
			++counts[mech.name];
		}
		for (vangers::script::LiveShopMech &mech : mechs) {
			const auto found = counts.find(mech.name);
			mech.stock = found != counts.end() ? found->second : 1;
		}
	};
	fill_stock(shop.mechs);
	fill_stock(shop.owned_mechs);
	return shop;
}

class UvsLiveCommandSink final: public vangers::script::LiveCommandSink {
  public:
	bool Apply(const vangers::script::LiveCommand &command, std::string *error) override {
		const auto found = actors_by_id.find(command.actor_id);
		if (found == actors_by_id.end()) {
			if (error != nullptr) {
				*error = "live actor is gone";
			}
			return false;
		}
		uvsVanger *vanger = found->second;
		if (seen_actors.find(vanger) == seen_actors.end()) {
			if (error != nullptr) {
				*error = "live actor is gone";
			}
			return false;
		}

		switch (command.type) {
		case vangers::script::LiveCommandType::AddItem:
			return vangers::uvs::AddItems(vanger, command.item, command.count, error);
		case vangers::script::LiveCommandType::RemoveItem:
			return vangers::uvs::RemoveItems(vanger, command.item, command.count, error);
		case vangers::script::LiveCommandType::DropItem:
			return vangers::uvs::DropItem(vanger, command.item, command.count, error);
		case vangers::script::LiveCommandType::AttachDevice:
			return vangers::uvs::AttachDevice(vanger, command.item, command.slot, error);
		case vangers::script::LiveCommandType::DetachDevice:
			return vangers::uvs::DetachDevice(vanger, command.item, error);
		case vangers::script::LiveCommandType::UseItem:
			return vangers::uvs::UseItem(vanger, command.item, error);
		case vangers::script::LiveCommandType::FireWeapon:
			return vangers::uvs::FireWeapon(vanger, command.slot, error);
		case vangers::script::LiveCommandType::ReloadWeapon:
			return vangers::uvs::ReloadWeapon(vanger, command.slot, error);
		case vangers::script::LiveCommandType::SetWeaponMode:
			return vangers::uvs::SetWeaponMode(vanger, command.slot, command.count, error);
		case vangers::script::LiveCommandType::Buy:
			return vangers::uvs::BuyFromShop(vanger, command.item, command.count, error);
		case vangers::script::LiveCommandType::Sell:
			return vangers::uvs::SellToShop(vanger, command.item, command.count, error);
		case vangers::script::LiveCommandType::RestockItem:
			return vangers::uvs::RestockShopItem(vanger, command.item, command.count, error);
		case vangers::script::LiveCommandType::AssortItem:
			return vangers::uvs::AssortShopItem(vanger, command.item, command.count, error);
		case vangers::script::LiveCommandType::RestockMech:
			return vangers::uvs::RestockShopMech(vanger, command.mech, command.count, error);
		case vangers::script::LiveCommandType::BuyMech:
			return vangers::uvs::BuyMechFromShop(vanger, command.mech, error);
		case vangers::script::LiveCommandType::SellMech:
			return vangers::uvs::SellMechToShop(vanger, command.mech, error);
		case vangers::script::LiveCommandType::SetStage:
			return vangers::uvs::SetTownStage(vanger, command.count, error);
		case vangers::script::LiveCommandType::SetEnergy:
			return vangers::uvs::SetUnitEnergy(vanger, command.count, error);
		case vangers::script::LiveCommandType::SetOxygen:
			return vangers::uvs::SetUnitOxygen(vanger, command.count, error);
		case vangers::script::LiveCommandType::Damage:
			return vangers::uvs::DamageUnit(vanger, command.count, error);
		case vangers::script::LiveCommandType::Move:
			return orders_.Move(vanger, command.actor_id, command.x, command.y, error);
		case vangers::script::LiveCommandType::EnterTown:
			return orders_.EnterTown(vanger, command.actor_id, command.target, error);
		case vangers::script::LiveCommandType::Travel:
			return orders_.Travel(vanger, command.actor_id, command.target, error);
		case vangers::script::LiveCommandType::Teleport:
			return orders_.Teleport(vanger, command.actor_id, command.target, error);
		case vangers::script::LiveCommandType::UniverseEnterTown:
			return orders_.UniverseEnterTown(vanger, command.target, error);
		case vangers::script::LiveCommandType::UniverseTravel:
			return orders_.UniverseTravel(vanger, command.target, error);
		}
		if (error != nullptr) {
			*error = "unknown live command";
		}
		return false;
	}

	void Advance(const std::unordered_map<std::uint32_t, uvsVanger *> &actors) {
		orders_.Advance(actors);
	}

	void Reset() {
		orders_.Clear();
	}

  private:
	vangers::uvs::LiveOrderController orders_;
};

UvsLiveCommandSink command_sink;

class GameEffectSink: public vangers::script::LiveEffectSink {
  public:
	bool Apply(const vangers::script::EffectRequest &request, std::string *error) override {
		if (request.kind == "effect") {
			int effect_id = request.effect_id;
			if (session != nullptr && session->IsInitialized()) {
				const vangers::script::EffectDefinition *effect =
					session->Data().FindModEffect(request.name);
				if (effect != nullptr && effect->effect_id >= 0) {
					effect_id = effect->effect_id;
				}
			}
			return LiveCreateExplosion(request.x, request.y, effect_id, request.power, error);
		}
		if (error != nullptr) {
			*error = "unsupported live effect kind: " + request.kind;
		}
		return false;
	}
};

class GameAudioSink: public vangers::script::LiveAudioSink {
  public:
	bool Apply(const vangers::script::AudioRequest &request, std::string *error) override {
		if (request.kind == vangers::script::AudioRequestKind::Music) {
			if (session == nullptr || !session->IsInitialized()) {
				if (error != nullptr) {
					*error = "live music session is unavailable";
				}
				return false;
			}
			const vangers::script::MusicDefinition *music = session->Data().FindMusic(request.name);
			if (music == nullptr || music->file.empty()) {
				if (error != nullptr) {
					*error = "unknown live music track: " + request.name;
				}
				return false;
			}
			std::error_code ec;
			if (!std::filesystem::is_regular_file(music->file, ec)) {
				if (error != nullptr) {
					*error = "missing live music file: " + music->file;
				}
				return false;
			}
			return LivePlayMusicFile(music->file, error);
		}
		if (session != nullptr && session->IsInitialized()) {
			const vangers::script::SoundDefinition *sound = session->Data().FindSound(request.name);
			if (sound != nullptr && !sound->file.empty()) {
				return LivePlaySoundFile(sound->file, error);
			}
		}
		return LivePlayEffect(request.name, error);
	}
};

GameEffectSink game_effect_sink;
GameAudioSink game_audio_sink;

class GamePhysicalSink: public vangers::script::LivePhysicalSink {
  public:
	bool Spawn(const vangers::script::LivePhysicalSpawn &spawn, std::string *error) override {
		if (session == nullptr || !session->IsInitialized()) {
			if (error != nullptr) {
				*error = "live scripted session is unavailable";
			}
			return false;
		}
		const vangers::script::TypeRecord *record =
			session->Data().Types().Find(spawn.category, spawn.object_type);
		if (record == nullptr) {
			if (error != nullptr) {
				*error = "unknown scripted type: " + spawn.object_type;
			}
			return false;
		}
		switch (spawn.category) {
		case vangers::script::TypeCategory::Object: {
			if (record->model.empty()) {
				return true;
			}
			vangers::uvs::ScriptedWorldSpawnRequest request;
			request.id = spawn.id;
			request.model = record->model;
			request.x = static_cast<int>(spawn.x);
			request.y = static_cast<int>(spawn.y);
			request.z = static_cast<int>(spawn.z);
			return vangers::uvs::ScriptedWorldSpawn(request, error);
		}
		case vangers::script::TypeCategory::Sensor:
		case vangers::script::TypeCategory::Engine: {
			vangers::uvs::ScriptedVolumeSpawnRequest request;
			request.id = spawn.id;
			request.kind = spawn.category == vangers::script::TypeCategory::Sensor
							   ? vangers::uvs::ScriptedVolumeKind::Sensor
							   : vangers::uvs::ScriptedVolumeKind::Engine;
			request.x = static_cast<int>(spawn.x);
			request.y = static_cast<int>(spawn.y);
			request.z = static_cast<int>(spawn.z);
			request.radius = record->radius;
			request.height = record->height;
			if (spawn.category == vangers::script::TypeCategory::Engine) {
				request.model = record->model;
				request.engine_mode = record->engine_mode;
				request.open_time = record->open_time;
				request.close_time = record->close_time;
				request.active_phase = record->active_phase;
				request.deactive_phase = record->deactive_phase;
				request.sound_id = record->sound_id;
				request.lock_flag = record->lock_flag;
				request.town = record->town;
			}
			return vangers::uvs::ScriptedVolumeSpawn(request, error);
		}
		case vangers::script::TypeCategory::Bullet: {
			if (record->template_name.empty()) {
				return true;
			}
			const vangers::script::BulletDefinition *bullet =
				session->Data().FindBullet(record->template_name);
			if (bullet == nullptr) {
				if (error != nullptr) {
					*error = "unknown base bullet template: " + record->template_name;
				}
				return false;
			}
			vangers::uvs::ScriptedBulletSpawnRequest request;
			request.id = spawn.id;
			request.bullet_id = bullet->bullet_id;
			request.x = static_cast<int>(spawn.x);
			request.y = static_cast<int>(spawn.y);
			request.z = static_cast<int>(spawn.z);
			return vangers::uvs::ScriptedBulletSpawn(request, error);
		}
		case vangers::script::TypeCategory::Device: {
			if (record->template_name.empty()) {
				return true;
			}
			vangers::uvs::ScriptedDeviceSpawnRequest request;
			request.id = spawn.id;
			request.type = record->name;
			request.template_name = record->template_name;
			request.model = record->model;
			request.item_name = record->item_name;
			request.energy = record->device_energy;
			request.cooldown = record->device_cooldown;
			request.ammo = record->device_ammo;
			if (!record->item_name.empty()) {
				const vangers::script::ItemDefinition *item =
					session->Data().FindItem(record->item_name);
				if (item != nullptr) {
					request.item_name = item->name;
				}
			}
			if (!request.item_name.empty() && vangers::legacy::item_table() != nullptr) {
				for (int index = 0; index < vangers::legacy::max_item_type(); ++index) {
					const uvsItemType *item = vangers::legacy::item_table()[index];
					if (item != nullptr && item->name != nullptr &&
						request.item_name == item->name) {
						request.item_type = index;
						break;
					}
				}
			}
			request.x = static_cast<int>(spawn.x);
			request.y = static_cast<int>(spawn.y);
			request.z = static_cast<int>(spawn.z);
			return vangers::uvs::ScriptedDeviceSpawn(request, error);
		}
		default:
			return true;
		}
	}

	bool
	Despawn(vangers::script::TypeCategory category, std::uint32_t id, std::string *error) override {
		switch (category) {
		case vangers::script::TypeCategory::Object:
			return vangers::uvs::ScriptedWorldDespawn(id, error);
		case vangers::script::TypeCategory::Sensor:
		case vangers::script::TypeCategory::Engine:
			return vangers::uvs::ScriptedVolumeDespawn(
				id,
				category == vangers::script::TypeCategory::Sensor
					? vangers::uvs::ScriptedVolumeKind::Sensor
					: vangers::uvs::ScriptedVolumeKind::Engine,
				error
			);
		case vangers::script::TypeCategory::Bullet:
			return vangers::uvs::ScriptedBulletDespawn(id, error);
		case vangers::script::TypeCategory::Device:
			return vangers::uvs::ScriptedDeviceDespawn(id, error);
		default:
			return true;
		}
	}

	void Reset() override {
		vangers::uvs::ScriptedWorldReset();
	}

	bool SaveState(std::string *data, std::string *error) override {
		return vangers::uvs::ScriptedWorldSaveEngineState(data, error);
	}

	bool LoadState(std::string_view data, std::string *error) override {
		return vangers::uvs::ScriptedWorldLoadEngineState(data, error);
	}
};

GamePhysicalSink game_physical_sink;

std::string ResolveLiveScriptRoot() {
	return vangers::core::ResolveScriptsRoot("live/init.lua");
}

bool HasGamePrmData(const std::filesystem::path &directory) {
	std::error_code ec;
	return std::filesystem::is_regular_file(directory / "worlds.prm", ec) &&
		   std::filesystem::is_regular_file(directory / "car.prm", ec) &&
		   std::filesystem::is_regular_file(directory / "price.prm", ec);
}

std::string ResolveLiveDataRoot() {
	const char *configured = std::getenv("VANGERS_LIVE_DATA_ROOT");
	if (configured != nullptr && configured[0] != '\0') {
		return configured;
	}

	// Full scripting is the default, so look for the normal game data layout
	// before falling back to a data-less session. The explicit environment
	// variable still wins and keeps hard-failing on a bad path.
	std::vector<std::filesystem::path> candidates;
	candidates.emplace_back(".");
	candidates.emplace_back("data");
	candidates.emplace_back("vangers/bin");
	candidates.emplace_back("../data");
	if (__internal_argv != nullptr && __internal_argv[0] != nullptr &&
		__internal_argv[0][0] != '\0') {
		std::error_code ec;
		const std::filesystem::path executable = std::filesystem::absolute(__internal_argv[0], ec);
		if (!ec) {
			const std::filesystem::path directory = executable.parent_path();
			candidates.push_back(directory);
			candidates.push_back(directory / "data");
			// Development builds put the executable in build/src while the
			// game data stays in the checkout's vangers/bin.
			candidates.push_back(directory / ".." / ".." / "vangers" / "bin");
		}
	}
	for (const std::filesystem::path &candidate : candidates) {
		if (HasGamePrmData(candidate)) {
			return candidate.string();
		}
	}
	return {};
}

bool StartSession() {
	session_needs_reload = false;
	command_sink.Reset();
	pending_tabutask_events.clear();
	dropped_tabutask_events = 0;
	tabutask_error_count = 0;
	const std::string root = ResolveLiveScriptRoot();
	const std::string data_root = ResolveLiveDataRoot();
	session = std::make_unique<vangers::script::LiveScriptSession>(root, data_root);
	session->SetAllowedDomains(ScriptingConfig().domains);
	session->SetExtTypesEnabled(ScriptingConfig().ext_types);
	session->SetSaveRecoveryEnabled(true);
	std::string error;
	if (!session->Initialize(&error)) {
		std::cerr << "live scripting init failed: " << error << '\n';
		session.reset();
		disabled = true;
		return false;
	}
	for (const auto &module : session->Modules()) {
		if (module.status == vangers::script::LiveModuleStatus::Failed) {
			std::cerr << "live module failed: " << module.name << ": " << module.detail << '\n';
		}
	}
	session->SetCommandSink(&command_sink);
	session->SetEffectSink(&game_effect_sink);
	session->SetAudioSink(&game_audio_sink);
	session->SetPhysicalSink(&game_physical_sink);
	NetworkAttachLiveSession(session.get());
	xtSetKeyEventHandler(&LiveKeyEvent);
	vangers::uvs::ScriptedWorldSetTouchCallback(&uvsLiveScriptedWorldTouch);
	vangers::uvs::ScriptedWorldSetDeviceEventCallback(&uvsLiveScriptedDeviceEvent);
	uvsLiveRegisterScriptedDeviceTypes();
	session->SetCommandApplicationEnabled(
		ScriptingConfig().mode == vangers::core::ScriptingMode::On
	);
	if (ScriptingConfig().mode == vangers::core::ScriptingMode::Shadow) {
		std::cerr << "live scripting runs in shadow mode; commands are not applied\n";
	}
	if (has_pending_script_state) {
		if (!session->LoadScriptState(pending_script_state, &error)) {
			std::cerr << "live scripting state load failed: " << error << '\n';
		}
		for (const std::string &warning : session->LastSaveWarnings()) {
			std::cerr << "live scripting save recovery: " << warning << '\n';
		}
		pending_script_state.clear();
		has_pending_script_state = false;
	}
	return true;
}

} // namespace

void uvsLiveNotifyTabutaskEvent(int kind, int index, int resolution) {
	QueueTabutaskEvent(kind, index, resolution);
}

bool uvsLiveShopPriceLines(const uvsLiveShopPriceData &data, std::vector<uvsLiveUiLine> *lines) {
	if (lines == nullptr) {
		return false;
	}
	lines->clear();
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	using vangers::script::DecisionValue;
	using vangers::script::DecisionValueKind;
	std::vector<DecisionValue> arguments{
		DecisionValue::String(data.mode),
		DecisionValue::String(data.kind),
		DecisionValue::Boolean(data.has_data),
		DecisionValue::Boolean(data.has_params),
		DecisionValue::Boolean(data.sell),
		DecisionValue::Boolean(data.world_unable),
		DecisionValue::Boolean(data.broken),
		DecisionValue::String(data.name),
		DecisionValue::Number(data.price),
		DecisionValue::Number(data.sell_price),
		DecisionValue::String(data.damage),
		DecisionValue::String(data.load),
		DecisionValue::String(data.shots),
		DecisionValue::String(data.burst),
		DecisionValue::String(data.energy_shield),
		DecisionValue::String(data.restoring_speed),
		DecisionValue::String(data.mechanic_armor),
		DecisionValue::String(data.velocity),
		DecisionValue::String(data.spiral_capacity),
		DecisionValue::String(data.air_reserve),
		DecisionValue::String(data.working_time),
		DecisionValue::String(data.in_pack),
	};
	std::vector<DecisionValue> results;
	std::string error;
	if (!session->Engine().CallDecision(
			"vangers.ui.shop_price.decision", arguments, &results, &error
		)) {
		return false;
	}
	if (results.empty() || results.size() % 2 != 0) {
		return false;
	}
	for (std::size_t index = 0; index < results.size(); index += 2) {
		if (results[index].kind != DecisionValueKind::String ||
			results[index + 1].kind != DecisionValueKind::Boolean) {
			lines->clear();
			return false;
		}
		uvsLiveUiLine line;
		line.text = std::move(results[index].text);
		line.highlight = results[index + 1].boolean;
		lines->push_back(std::move(line));
	}
	return !lines->empty();
}

bool uvsLiveShopInfoLines(
	const std::string &name,
	bool has_data,
	int sell_price,
	bool has_shop,
	bool world_unable,
	std::vector<uvsLiveUiLine> *lines
) {
	if (lines == nullptr) {
		return false;
	}
	lines->clear();
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	using vangers::script::DecisionValue;
	std::vector<DecisionValue> arguments{
		DecisionValue::String(name),
		DecisionValue::Boolean(has_data),
		DecisionValue::Number(sell_price),
		DecisionValue::Boolean(has_shop),
		DecisionValue::Boolean(world_unable),
	};
	std::vector<DecisionValue> results;
	std::string error;
	if (!session->Engine().CallDecision(
			"vangers.ui.shop_info.decision", arguments, &results, &error
		)) {
		return false;
	}
	if (results.empty() || results.size() % 2 != 0) {
		return false;
	}
	for (std::size_t index = 0; index < results.size(); index += 2) {
		if (results[index].kind != vangers::script::DecisionValueKind::String ||
			results[index + 1].kind != vangers::script::DecisionValueKind::Boolean) {
			lines->clear();
			return false;
		}
		uvsLiveUiLine line;
		line.text = std::move(results[index].text);
		line.highlight = results[index + 1].boolean;
		lines->push_back(std::move(line));
	}
	return !lines->empty();
}

bool uvsLiveShopListRows(
	const std::string &mode,
	const std::vector<uvsLiveShopListEntry> &entries,
	std::vector<uvsLiveShopListRow> *rows
) {
	if (rows == nullptr) {
		return false;
	}
	rows->clear();
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	using vangers::script::DecisionValue;
	using vangers::script::DecisionValueKind;
	std::vector<DecisionValue> arguments;
	arguments.reserve(2 + entries.size() * 5);
	arguments.push_back(DecisionValue::String(mode));
	arguments.push_back(DecisionValue::Number(static_cast<double>(entries.size())));
	for (const uvsLiveShopListEntry &entry : entries) {
		arguments.push_back(DecisionValue::Boolean(entry.has_data));
		arguments.push_back(DecisionValue::Boolean(entry.has_name));
		arguments.push_back(DecisionValue::Number(entry.class_id));
		arguments.push_back(DecisionValue::String(entry.name));
		arguments.push_back(DecisionValue::Number(entry.code));
	}
	std::vector<DecisionValue> results;
	std::string error;
	if (!session->Engine().CallDecision(
			"vangers.ui.shop_list.decision", arguments, &results, &error
		)) {
		return false;
	}
	if (results.size() % 2 != 0) {
		return false;
	}
	for (std::size_t index = 0; index < results.size(); index += 2) {
		if (results[index].kind != DecisionValueKind::String ||
			results[index + 1].kind != DecisionValueKind::Number) {
			rows->clear();
			return false;
		}
		uvsLiveShopListRow row;
		row.name = std::move(results[index].text);
		row.code = results[index + 1].AsInt();
		rows->push_back(std::move(row));
	}
	return true;
}

bool uvsLiveInventoryInfoLines(
	const uvsLiveInventoryInfoData &data,
	std::vector<uvsLiveUiLine> *lines
) {
	if (lines == nullptr) {
		return false;
	}
	lines->clear();
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	using vangers::script::DecisionValue;
	using vangers::script::DecisionValueKind;
	std::vector<DecisionValue> arguments{
		DecisionValue::String(data.name),
		DecisionValue::Number(static_cast<double>(data.comments.size())),
		DecisionValue::Boolean(data.has_load),
		DecisionValue::String(data.load),
		DecisionValue::Boolean(data.has_price),
		DecisionValue::Boolean(data.price_defined),
		DecisionValue::Number(data.price),
	};
	arguments.reserve(arguments.size() + data.comments.size());
	for (const std::string &comment : data.comments) {
		arguments.push_back(DecisionValue::String(comment));
	}
	std::vector<DecisionValue> results;
	std::string error;
	if (!session->Engine().CallDecision(
			"vangers.ui.inventory_info.decision", arguments, &results, &error
		)) {
		return false;
	}
	if (results.empty() || results.size() % 2 != 0) {
		return false;
	}
	for (std::size_t index = 0; index < results.size(); index += 2) {
		if (results[index].kind != DecisionValueKind::String ||
			results[index + 1].kind != DecisionValueKind::Boolean) {
			lines->clear();
			return false;
		}
		uvsLiveUiLine line;
		line.text = std::move(results[index].text);
		line.highlight = results[index + 1].boolean;
		lines->push_back(std::move(line));
	}
	return true;
}

bool uvsLiveDialogMenuRows(
	bool has_prefix,
	const std::string &prefix,
	const std::vector<std::string> &answers,
	bool has_postfix,
	const std::string &postfix,
	std::vector<uvsLiveDialogMenuRow> *rows
) {
	if (rows == nullptr) {
		return false;
	}
	rows->clear();
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	using vangers::script::DecisionValue;
	using vangers::script::DecisionValueKind;
	std::vector<DecisionValue> arguments{
		DecisionValue::Boolean(has_prefix),
		DecisionValue::String(prefix),
		DecisionValue::Number(static_cast<double>(answers.size())),
		DecisionValue::Boolean(has_postfix),
		DecisionValue::String(postfix),
	};
	arguments.reserve(arguments.size() + answers.size());
	for (const std::string &answer : answers) {
		arguments.push_back(DecisionValue::String(answer));
	}
	std::vector<DecisionValue> results;
	std::string error;
	if (!session->Engine().CallDecision(
			"vangers.ui.dialog_answers.decision", arguments, &results, &error
		)) {
		return false;
	}
	if (results.empty() || results.size() % 3 != 0) {
		return false;
	}
	for (std::size_t index = 0; index < results.size(); index += 3) {
		if (results[index].kind != DecisionValueKind::Number ||
			results[index + 1].kind != DecisionValueKind::String ||
			results[index + 2].kind != DecisionValueKind::Number) {
			rows->clear();
			return false;
		}
		uvsLiveDialogMenuRow row;
		row.kind = results[index].AsInt();
		row.text = std::move(results[index + 1].text);
		row.code = results[index + 2].AsInt();
		rows->push_back(std::move(row));
	}
	return true;
}

bool uvsLiveInventoryPickup(const std::string &kind, bool current, bool *enabled) {
	if (enabled == nullptr) {
		return false;
	}
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	using vangers::script::DecisionValue;
	using vangers::script::DecisionValueKind;
	std::vector<DecisionValue> arguments{
		DecisionValue::String(kind),
		DecisionValue::Boolean(current),
	};
	std::vector<DecisionValue> results;
	std::string error;
	if (!session->Engine().CallDecision(
			"vangers.ui.inventory_pickup.decision", arguments, &results, &error
		)) {
		return false;
	}
	if (results.size() != 1 || results[0].kind != DecisionValueKind::Boolean) {
		return false;
	}
	*enabled = results[0].boolean;
	return true;
}

bool uvsLiveActIntPrompt(int id, std::string *text) {
	if (text == nullptr || session == nullptr || !session->IsInitialized()) {
		return false;
	}
	using vangers::script::DecisionValue;
	using vangers::script::DecisionValueKind;
	std::vector<DecisionValue> arguments{DecisionValue::Number(id)};
	std::vector<DecisionValue> results;
	std::string error;
	if (!session->Engine().CallDecision(
			"vangers.ui.tutorial_prompts.key", arguments, &results, &error
		)) {
		return false;
	}
	if (results.size() != 1 || results[0].kind != DecisionValueKind::String) {
		return false;
	}
	return vangers::script::LookupUiText(session->Engine(), results[0].text, text, &error);
}

bool uvsLiveTimePanelLines(
	int day,
	int hour,
	int minute,
	int second,
	std::string *label,
	std::string *time_text
) {
	if (label == nullptr || time_text == nullptr) {
		return false;
	}
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	using vangers::script::DecisionValue;
	using vangers::script::DecisionValueKind;
	std::vector<DecisionValue> arguments{
		DecisionValue::Number(day),
		DecisionValue::Number(hour),
		DecisionValue::Number(minute),
		DecisionValue::Number(second),
	};
	std::vector<DecisionValue> results;
	std::string error;
	if (!session->Engine().CallDecision(
			"vangers.ui.time_info.decision", arguments, &results, &error
		)) {
		return false;
	}
	if (results.size() != 2 || results[0].kind != DecisionValueKind::String ||
		results[1].kind != DecisionValueKind::String) {
		return false;
	}
	*label = std::move(results[0].text);
	*time_text = std::move(results[1].text);
	return true;
}

bool uvsLiveWorldMessages(const std::string &language, std::vector<uvsLiveWorldMessage> *messages) {
	if (messages == nullptr) {
		return false;
	}
	messages->clear();
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	using vangers::script::DecisionValue;
	using vangers::script::DecisionValueKind;
	std::string error;
	std::vector<DecisionValue> count_result;
	if (!session->Engine().CallDecision(
			"vangers.ui.world_messages.count", {}, &count_result, &error
		) ||
		count_result.size() != 1 || count_result[0].kind != DecisionValueKind::Number) {
		return false;
	}
	const int count = count_result[0].AsInt();
	if (count < 0) {
		return false;
	}
	messages->reserve(static_cast<std::size_t>(count));
	for (int message_index = 1; message_index <= count; ++message_index) {
		std::vector<DecisionValue> results;
		if (!session->Engine().CallDecision(
				"vangers.ui.world_messages.decision",
				{
					DecisionValue::Number(message_index),
					DecisionValue::String(language),
				},
				&results,
				&error
			)) {
			messages->clear();
			return false;
		}
		if (results.size() < 2 || results[0].kind != DecisionValueKind::Number ||
			results[1].kind != DecisionValueKind::Number) {
			messages->clear();
			return false;
		}
		uvsLiveWorldMessage message;
		message.type = results[0].AsInt();
		const int line_count = results[1].AsInt();
		if (line_count < 0 || results.size() != 2 + static_cast<std::size_t>(line_count) * 3) {
			messages->clear();
			return false;
		}
		message.lines.reserve(static_cast<std::size_t>(line_count));
		std::size_t index = 2;
		for (int line_index = 0; line_index < line_count; ++line_index) {
			if (results[index].kind != DecisionValueKind::Number ||
				results[index + 1].kind != DecisionValueKind::Number ||
				results[index + 2].kind != DecisionValueKind::String) {
				messages->clear();
				return false;
			}
			uvsLiveWorldMessageLine line;
			line.time = results[index].AsInt();
			line.color = results[index + 1].AsInt();
			line.text = std::move(results[index + 2].text);
			message.lines.push_back(std::move(line));
			index += 3;
		}
		messages->push_back(std::move(message));
	}
	return true;
}

bool uvsLiveScriptingStart() {
	if (disabled || !LiveScriptingEnabled()) {
		return false;
	}
	if (session == nullptr && !StartSession()) {
		return false;
	}
	if (session != nullptr) {
		// Keep the Lua UI catalog in sync with the legacy language even when
		// the layout renderer is disabled or has not opened a screen yet.
		const char *language = lang() == RUSSIAN ? "ru" : "en";
		std::string language_error;
		vangers::script::SelectUiLanguage(session->Engine(), language, &language_error);
	}
	return session != nullptr;
}

vangers::script::LiveScriptSession *uvsLiveScriptingSession() {
	return session.get();
}

const char *uvsLiveCurrentWorldName() {
	if (vangers::legacy::current_world() < 0 || vangers::legacy::current_world() >= WORLD_MAX) {
		return "";
	}
	const uvsWorld *world = vangers::legacy::world_table()[vangers::legacy::current_world()];
	return world != nullptr && world->name != nullptr ? world->name : "";
}

void uvsLiveShowWorldMessage(const char *text) {
	if (text != nullptr && *text != '\0') {
		aiPromptWorldMessage(text);
	}
}

bool uvsLiveApplyItemDefinitions() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	const std::vector<vangers::script::ItemDefinition> mod_items = session->Data().ModItems();
	if (mod_items.empty()) {
		return true;
	}
	std::vector<vangers::uvs::LiveItemDefinition> definitions;
	definitions.reserve(mod_items.size());
	for (const vangers::script::ItemDefinition &item : mod_items) {
		vangers::uvs::LiveItemDefinition definition;
		definition.name = item.name;
		definition.type = item.status >= 0 ? item.status : item.type;
		definition.steeler_full = item.steeler_full;
		definition.steeler_empty = item.steeler_empty;
		definition.size = item.size;
		definition.count = item.count;
		definition.param1 = item.param1;
		definition.param2 = item.param2;
		definition.shop = item.shop;
		definition.price = item.price;
		definition.sell_price = item.sell_price;
		definitions.push_back(std::move(definition));
	}
	std::vector<std::string> warnings;
	std::string error;
	if (!vangers::uvs::AppendItemDefinitions(definitions, &warnings, &error)) {
		std::cerr << "live content definitions failed: " << error << '\n';
		return false;
	}
	for (const std::string &warning : warnings) {
		std::cerr << "live content item skipped: " << warning << '\n';
	}
	return true;
}

bool uvsLiveRegisterScriptedDeviceTypes() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	if (!vangers::uvs::ScriptedWorldDeviceCatalogReady()) {
		// The world has not opened its item/device tables yet. ItemD.Init calls
		// this again after the base templates exist.
		return true;
	}
	std::vector<vangers::uvs::ScriptedDeviceTypeDefinition> definitions;
	for (const vangers::script::TypeRecord &record : session->Data().Types().Records()) {
		if (record.category != vangers::script::TypeCategory::Device || record.item_name.empty() ||
			record.template_name.empty()) {
			continue;
		}
		vangers::uvs::ScriptedDeviceTypeDefinition definition;
		definition.type = record.name;
		definition.template_name = record.template_name;
		definition.energy = record.device_energy;
		definition.cooldown = record.device_cooldown;
		definition.ammo = record.device_ammo;
		const vangers::script::ItemDefinition *item = session->Data().FindItem(record.item_name);
		definition.item_name = item != nullptr ? item->name : record.item_name;
		definitions.push_back(std::move(definition));
	}
	std::vector<std::string> warnings;
	std::string error;
	if (!vangers::uvs::ScriptedWorldRegisterDeviceTypes(definitions, &warnings, &error)) {
		std::cerr << "scripted device registration failed: " << error << '\n';
		return false;
	}
	for (const std::string &warning : warnings) {
		std::cerr << "scripted device skipped: " << warning << '\n';
	}
	return true;
}

bool uvsLiveApplyMechDefinitions() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	const std::vector<vangers::script::MechDefinition> mod_mechs = session->Data().ModMechs();
	if (mod_mechs.empty()) {
		return true;
	}
	std::vector<vangers::uvs::LiveMechDefinition> definitions;
	definitions.reserve(mod_mechs.size());
	for (const vangers::script::MechDefinition &mech : mod_mechs) {
		vangers::uvs::LiveMechDefinition definition;
		definition.name = mech.name;
		definition.model = mech.model;
		definition.type = mech.type;
		definition.category = mech.category;
		definition.price = mech.price;
		definition.sell_price = mech.sell_price;
		for (int index = 0; index < 4; ++index) {
			definition.box[index] = mech.box[index];
		}
		definition.max_speed = mech.max_speed;
		definition.max_armor = mech.max_armor;
		definition.max_energy = mech.max_energy;
		definition.delta_energy = mech.delta_energy;
		definition.drop_energy = mech.drop_energy;
		definition.drop_time = mech.drop_time;
		definition.max_fire = mech.max_fire;
		definition.max_water = mech.max_water;
		definition.max_oxigen = mech.max_oxigen;
		definition.max_fly = mech.max_fly;
		definition.max_damage = mech.max_damage;
		definition.max_teleport = mech.max_teleport;
		definitions.push_back(std::move(definition));
	}
	std::vector<std::string> warnings;
	std::string error;
	if (!vangers::uvs::AppendMechDefinitions(definitions, &warnings, &error)) {
		std::cerr << "live mech definitions failed: " << error << '\n';
		return false;
	}
	for (const std::string &warning : warnings) {
		std::cerr << "live content mech skipped: " << warning << '\n';
	}
	return true;
}

bool uvsLiveApplyWorldDefinitions() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	const std::vector<vangers::script::WorldDefinition> mod_worlds = session->Data().ModWorlds();
	if (mod_worlds.empty()) {
		return true;
	}
	std::vector<vangers::uvs::LiveWorldDefinition> definitions;
	definitions.reserve(mod_worlds.size());
	for (const vangers::script::WorldDefinition &world : mod_worlds) {
		vangers::uvs::LiveWorldDefinition definition;
		definition.name = world.name;
		definition.x_power = world.x_power;
		definition.y_power = world.y_power;
		definition.add = world.add;
		definition.template_name = world.template_name;
		definition.light[0] = world.light[0];
		definition.light[1] = world.light[1];
		definition.light[2] = world.light[2];
		definitions.push_back(std::move(definition));
	}
	std::vector<std::string> warnings;
	std::string error;
	if (!vangers::uvs::ApplyWorldDefinitions(definitions, &warnings, &error)) {
		std::cerr << "live world definitions failed: " << error << '\n';
		return false;
	}
	for (const std::string &warning : warnings) {
		std::cerr << "live content world skipped: " << warning << '\n';
	}
	return true;
}

bool uvsLiveApplyWorldAdditions() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	const std::vector<vangers::script::WorldDefinition> mod_worlds = session->Data().ModWorlds();
	if (mod_worlds.empty()) {
		return true;
	}
	std::vector<vangers::uvs::LiveWorldDefinition> definitions;
	definitions.reserve(mod_worlds.size());
	for (const vangers::script::WorldDefinition &world : mod_worlds) {
		if (!world.add) {
			continue;
		}
		vangers::uvs::LiveWorldDefinition definition;
		definition.name = world.name;
		definition.x_power = world.x_power;
		definition.y_power = world.y_power;
		definition.add = true;
		definition.template_name = world.template_name;
		definition.light[0] = world.light[0];
		definition.light[1] = world.light[1];
		definition.light[2] = world.light[2];
		definitions.push_back(std::move(definition));
	}
	std::vector<std::string> warnings;
	std::string error;
	if (!vangers::uvs::ApplyWorldAdditions(definitions, &warnings, &error)) {
		std::cerr << "live world additions failed: " << error << '\n';
		return false;
	}
	for (const std::string &warning : warnings) {
		std::cerr << "live content world addition skipped: " << warning << '\n';
	}
	return true;
}

bool uvsLiveApplyTownDefinitions() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	const std::vector<vangers::script::TownDefinition> mod_towns = session->Data().ModTowns();
	if (mod_towns.empty()) {
		return true;
	}
	std::vector<vangers::uvs::LiveTownDefinition> definitions;
	definitions.reserve(mod_towns.size());
	for (const vangers::script::TownDefinition &town : mod_towns) {
		vangers::uvs::LiveTownDefinition definition;
		definition.name = town.name;
		definition.world = town.world;
		definition.x = town.x;
		definition.y = town.y;
		definition.add = town.add;
		definition.escave = town.kind == vangers::script::TownKind::Escave;
		definition.template_name = town.template_name;
		definitions.push_back(std::move(definition));
	}
	std::vector<std::string> warnings;
	std::string error;
	if (!vangers::uvs::ApplyTownDefinitions(definitions, &warnings, &error)) {
		std::cerr << "live town definitions failed: " << error << '\n';
		return false;
	}
	for (const std::string &warning : warnings) {
		std::cerr << "live content town skipped: " << warning << '\n';
	}
	return true;
}

bool uvsLiveApplyTownAdditions() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	const std::vector<vangers::script::TownDefinition> mod_towns = session->Data().ModTowns();
	if (mod_towns.empty()) {
		return true;
	}
	std::vector<vangers::uvs::LiveTownDefinition> definitions;
	definitions.reserve(mod_towns.size());
	for (const vangers::script::TownDefinition &town : mod_towns) {
		if (!town.add) {
			continue;
		}
		vangers::uvs::LiveTownDefinition definition;
		definition.name = town.name;
		definition.world = town.world;
		definition.x = town.x;
		definition.y = town.y;
		definition.add = true;
		definition.escave = town.kind == vangers::script::TownKind::Escave;
		definition.template_name = town.template_name;
		definitions.push_back(std::move(definition));
	}
	if (definitions.empty()) {
		return true;
	}
	std::vector<std::string> warnings;
	std::string error;
	if (!vangers::uvs::ApplyTownAdditions(definitions, &warnings, &error)) {
		std::cerr << "live town additions failed: " << error << '\n';
		return false;
	}
	for (const std::string &warning : warnings) {
		std::cerr << "live content town addition skipped: " << warning << '\n';
	}
	return true;
}

bool uvsLiveApplyTownBunches() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	const std::vector<vangers::script::TownDefinition> mod_towns = session->Data().ModTowns();
	for (const vangers::script::TownDefinition &definition : mod_towns) {
		if (!definition.add || definition.kind != vangers::script::TownKind::Escave) {
			continue;
		}
		uvsEscave *town =
			EscaveTail != nullptr
				? static_cast<uvsEscave *>(EscaveTail->seekName(definition.name.c_str()))
				: nullptr;
		if (town == nullptr || town->Pbunch != nullptr) {
			continue;
		}
		uvsEscave *template_town =
			EscaveTail != nullptr
				? static_cast<uvsEscave *>(EscaveTail->seekName(definition.template_name.c_str()))
				: nullptr;
		if (template_town == nullptr || !uvsCloneBunchForTown(town, template_town)) {
			std::cerr << "live content town bunch skipped: " << definition.name << '\n';
		}
	}
	return true;
}

bool uvsLiveApplyPassageDefinitions() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	const std::vector<vangers::script::PassageDefinition> mod_passages =
		session->Data().ModPassages();
	if (mod_passages.empty()) {
		return true;
	}
	std::vector<vangers::uvs::LivePassageDefinition> definitions;
	definitions.reserve(mod_passages.size());
	for (const vangers::script::PassageDefinition &passage : mod_passages) {
		vangers::uvs::LivePassageDefinition definition;
		definition.name = passage.name;
		definition.from_world = passage.from_world;
		definition.to_world = passage.to_world;
		definition.x = passage.x;
		definition.y = passage.y;
		definitions.push_back(std::move(definition));
	}
	std::vector<std::string> warnings;
	std::string error;
	if (!vangers::uvs::ApplyPassageDefinitions(definitions, &warnings, &error)) {
		std::cerr << "live passage definitions failed: " << error << '\n';
		return false;
	}
	for (const std::string &warning : warnings) {
		std::cerr << "live content passage skipped: " << warning << '\n';
	}
	return true;
}

bool uvsLiveApplyTabutaskDefinitions() {
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	const std::vector<vangers::script::TabutaskOfferDefinition> offers =
		session->Data().ModTabutaskOffers();
	if (offers.empty()) {
		return true;
	}
	std::vector<vangers::uvs::LiveTabutaskOfferDefinition> definitions;
	definitions.reserve(offers.size());
	for (const vangers::script::TabutaskOfferDefinition &offer : offers) {
		vangers::uvs::LiveTabutaskOfferDefinition definition;
		definition.name = offer.name;
		definition.town = offer.town;
		definition.world = offer.world;
		definition.target = offer.target;
		definition.target_town = offer.target_town;
		definition.work = offer.work;
		definition.work_id = session->Data().FindTabutaskWorkId(offer.work);
		definition.race_mech = offer.race_mech;
		definition.cash = offer.cash;
		definition.luck = offer.luck;
		definition.cycle = offer.cycle;
		definition.priority = offer.priority;
		definition.param = offer.param;
		definition.race_start = offer.race_start;
		definition.items = offer.items;
		definition.counts = offer.counts;
		definition.flags = offer.flags;
		definitions.push_back(std::move(definition));
	}
	std::vector<std::string> warnings;
	std::string error;
	if (!vangers::uvs::ApplyTabutaskDefinitions(definitions, &warnings, &error)) {
		std::cerr << "live tabutask definitions failed: " << error << '\n';
		return false;
	}
	for (const std::string &warning : warnings) {
		std::cerr << "live content tabutask skipped: " << warning << '\n';
	}
	return true;
}

bool uvsLiveParameterLines(int luck, int dominance, std::vector<uvsLiveUiLine> *lines) {
	if (lines == nullptr) {
		return false;
	}
	lines->clear();
	if (session == nullptr || !session->IsInitialized()) {
		return false;
	}
	std::vector<vangers::script::DecisionValue> arguments{
		vangers::script::DecisionValue::Number(luck),
		vangers::script::DecisionValue::Number(dominance),
	};
	std::vector<vangers::script::DecisionValue> results;
	std::string error;
	if (!session->Engine().CallDecision(
			"vangers.ui.parameters.decision", arguments, &results, &error
		)) {
		return false;
	}
	if (results.empty() || results.size() % 2 != 0) {
		return false;
	}
	for (std::size_t index = 0; index < results.size(); index += 2) {
		if (results[index + 1].kind != vangers::script::DecisionValueKind::Boolean) {
			lines->clear();
			return false;
		}
		std::string text;
		if (results[index].kind == vangers::script::DecisionValueKind::String) {
			text = results[index].text;
		} else if (results[index].kind == vangers::script::DecisionValueKind::Number) {
			// lua_isnumber also accepts numeric strings, so values such as
			// "42" arrive as numbers. The panel only shows integers.
			const double value = results[index].number;
			if (static_cast<double>(static_cast<long long>(value)) != value) {
				lines->clear();
				return false;
			}
			text = std::to_string(static_cast<long long>(value));
		} else {
			lines->clear();
			return false;
		}
		uvsLiveUiLine line;
		line.text = std::move(text);
		line.highlight = results[index + 1].boolean;
		lines->push_back(std::move(line));
	}
	return !lines->empty();
}

bool uvsLiveUiRendererEnabled() {
	return !disabled && session != nullptr && ScriptingConfig().ui_renderer &&
		   ScriptingConfig().mode == vangers::core::ScriptingMode::On;
}

void uvsLiveScriptedWorldQuant() {
	// Network-owned entities also use the scripted-world renderer, so world
	// switches must be processed even while Lua itself is disabled.
	vangers::uvs::ScriptedWorldQuant();
}

void uvsLiveScriptedWorldReset() {
	vangers::uvs::ScriptedWorldReset();
}

void uvsLiveScriptedWorldTouch(int kind, std::uint32_t id, int object_id, int x, int y, int z) {
	if (session == nullptr || !session->IsInitialized()) {
		return;
	}
	const vangers::script::TypeCategory category =
		kind == static_cast<int>(vangers::uvs::ScriptedVolumeKind::Engine)
			? vangers::script::TypeCategory::Engine
			: vangers::script::TypeCategory::Sensor;
	vangers::script::LuaObjectRuntime *runtime = session->LuaRuntime(category);
	if (runtime == nullptr) {
		return;
	}
	vangers::script::LuaObject other;
	other.id = static_cast<std::uint32_t>(object_id);
	other.type = "object";
	other.x = x;
	other.y = y;
	other.z = z;
	std::string error;
	if (!runtime->Touch(id, other, &error) && command_error_count < 20) {
		std::cerr << "scripted " << vangers::script::TypeCategorySlug(category)
				  << " touch failed: " << error << '\n';
		++command_error_count;
	}
}

void uvsLiveScriptedDeviceEvent(
	int event,
	const char *type,
	std::uint32_t id,
	int owner_id,
	int slot,
	int ammo,
	int cooldown
) {
	if (session == nullptr || !session->IsInitialized() || type == nullptr || type[0] == '\0') {
		return;
	}
	vangers::script::LuaObjectRuntime *runtime =
		session->LuaRuntime(vangers::script::TypeCategory::Device);
	if (runtime == nullptr) {
		return;
	}
	const char *hook = nullptr;
	switch (static_cast<vangers::uvs::ScriptedDeviceEvent>(event)) {
	case vangers::uvs::ScriptedDeviceEvent::In:
		hook = "device_in";
		break;
	case vangers::uvs::ScriptedDeviceEvent::Out:
		hook = "device_out";
		break;
	case vangers::uvs::ScriptedDeviceEvent::Active:
		hook = "device_active";
		break;
	case vangers::uvs::ScriptedDeviceEvent::Deactive:
		hook = "device_deactive";
		break;
	case vangers::uvs::ScriptedDeviceEvent::Quant:
		hook = "device_quant";
		break;
	case vangers::uvs::ScriptedDeviceEvent::Empty:
		hook = "device_empty";
		break;
	}
	if (hook == nullptr) {
		return;
	}
	vangers::script::BehaviorContext extra;
	extra.id = id;
	extra.type = type;
	extra.owner_id = static_cast<std::uint32_t>(owner_id);
	extra.slot = slot;
	extra.ammo = ammo;
	extra.cooldown = cooldown;
	std::string error;
	if (!runtime->Behaviors().CallHook(type, hook, extra, &error) && command_error_count < 20) {
		std::cerr << "scripted device " << hook << " failed: " << error << '\n';
		++command_error_count;
	}
	// Once a scripted device is attached, the inventory item (identified by its
	// uvsItemTable type) is the save authority. Drop the world-spawned store
	// entry so a later save cannot restore a duplicate in the world. The
	// physical StuffObject keeps the type and rules for device_quant/out hooks.
	if (static_cast<vangers::uvs::ScriptedDeviceEvent>(event) ==
		vangers::uvs::ScriptedDeviceEvent::In) {
		std::string despawn_error;
		runtime->Despawn(id, &despawn_error);
	}
}

void uvsLivePrepareGameModeWorldEntry() {
	if (disabled || !LiveScriptingEnabled()) {
		return;
	}
	if (session == nullptr && !StartSession()) {
		return;
	}
	if (session == nullptr || !session->IsInitialized()) {
		return;
	}
	NetworkGameModeSyncLiveSession(session.get(), 0);
	session->SetNowMs(static_cast<std::int64_t>(SDL_GetTicks()));
	session->PrepareGameModeWorldEntry();
}

void uvsLiveScriptingTick(std::uint64_t tick) {
	if (disabled || !LiveScriptingEnabled()) {
		return;
	}
	if (session_needs_reload) {
		session.reset();
		session_needs_reload = false;
	}
	if (session == nullptr && !StartSession()) {
		return;
	}

	std::string error;
	session->SetShop(CollectShop());
	std::vector<vangers::script::TabutaskState> tasks;
	if (TabuTable != nullptr && MAX_TABUTASK > 0) {
		for (int index = 0; index < MAX_TABUTASK; ++index) {
			if (TabuTable[index] != nullptr &&
				TabuTable[index]->status == UVS_TABUTASK_STATUS::ACTIVE) {
				tasks.push_back(SnapshotTabutask(index));
			}
		}
	}
	session->SetTabutasks(std::move(tasks));
	if (dropped_tabutask_events > 0 && tabutask_error_count < 20) {
		std::cerr << "tabutask event queue dropped " << dropped_tabutask_events << " events\n";
		dropped_tabutask_events = 0;
		++tabutask_error_count;
	}
	if (!pending_tabutask_events.empty()) {
		std::string tabutask_error;
		if (!session->DispatchTabutaskEvents(pending_tabutask_events, &tabutask_error) &&
			tabutask_error_count < 20) {
			std::cerr << "tabutask hook failed: " << tabutask_error << '\n';
			++tabutask_error_count;
		}
		pending_tabutask_events.clear();
	}
	NetworkGameModeSyncLiveSession(session.get(), tick);
	session->SetNowMs(static_cast<std::int64_t>(SDL_GetTicks()));
	if (!session->SetActors(CollectActors(), &error) || !session->Tick(tick, &error)) {
		std::cerr << "live scripting tick failed: " << error << '\n';
		game_physical_sink.Reset();
		session.reset();
		command_sink.Reset();
		pending_tabutask_events.clear();
		disabled = true;
		return;
	}
	command_sink.Advance(actors_by_id);
	ApplyTabutaskCompletions();

	for (const auto &result : session->CommandResults()) {
		if (!result.applied && command_error_count < 20) {
			std::cerr << "live command rejected: " << result.error << '\n';
			++command_error_count;
		}
	}
}

void uvsLiveScriptingSave(XStream &stream) {
	if (session == nullptr || !session->IsInitialized()) {
		return;
	}

	std::string state;
	std::string error;
	if (!session->SaveScriptState(&state, &error)) {
		std::cerr << "live scripting state save failed: " << error << '\n';
		return;
	}

	std::string blob;
	if (!vangers::script::EncodeLiveSaveBlob(state, &blob, &error)) {
		std::cerr << "live scripting state save failed: " << error << '\n';
		return;
	}
	stream.write(blob.data(), static_cast<unsigned long>(blob.size()));

	// Type-aware saves carry a fixed footer so the full-game loader can reject
	// a different catalog or pack set before uniVangLoad mutates the tables.
	if (session->Data().Types().IsSealed()) {
		vangers::script::LiveSaveFooter footer;
		footer.sim_hash = session->Data().Types().SimHash();
		footer.content_hash = session->Data().Types().ContentHash();
		const std::vector<std::string> &packs = session->Data().LoadedContentPacks();
		footer.pack_count = static_cast<std::uint32_t>(packs.size());
		footer.pack_hash = vangers::script::PackListHash(packs);
		std::string footer_data;
		if (!vangers::script::AppendLiveSaveFooter(footer, &footer_data, &error)) {
			std::cerr << "live scripting save footer failed: " << error << '\n';
			return;
		}
		stream.write(footer_data.data(), static_cast<unsigned long>(footer_data.size()));
	}
}

bool uvsLivePreflightSave(XStream &stream, std::string *error) {
	if (error != nullptr) {
		error->clear();
	}
	if (session == nullptr || !session->IsInitialized()) {
		return true;
	}
	const long size = stream.size();
	if (size < static_cast<long>(vangers::script::kLiveSaveFooterSize)) {
		return true;
	}
	const long position = stream.tell();
	stream.seek(size - static_cast<long>(vangers::script::kLiveSaveFooterSize), XS_BEG);
	std::string footer_data(vangers::script::kLiveSaveFooterSize, '\0');
	const unsigned long read =
		stream.read(footer_data.data(), static_cast<unsigned long>(footer_data.size()));
	stream.seek(position, XS_BEG);
	if (read != footer_data.size()) {
		return true;
	}

	bool present = false;
	vangers::script::LiveSaveFooter footer;
	std::string read_error;
	if (!vangers::script::ReadLiveSaveFooter(footer_data, &footer, &present, &read_error)) {
		if (error != nullptr) {
			*error = read_error;
		}
		return false;
	}
	if (!present) {
		// A legacy save has no type-aware footer. Loading it with item-adding
		// mods would change MAX_ITEM_TYPE and make the saved shop arrays
		// unreadable, so reject it before uniVangLoad mutates the tables.
		if (!session->Data().ModItems().empty()) {
			if (error != nullptr) {
				*error = "save was created without the loaded item mods; start a new game "
						 "or remove item-adding mods";
			}
			return false;
		}
		return true;
	}
	if (!session->Data().Types().IsSealed()) {
		if (error != nullptr) {
			*error = "save requires --ext-types=on";
		}
		return false;
	}
	const std::vector<std::string> &packs = session->Data().LoadedContentPacks();
	if (footer.sim_hash != session->Data().Types().SimHash() ||
		footer.content_hash != session->Data().Types().ContentHash() ||
		footer.pack_count != packs.size() ||
		footer.pack_hash != vangers::script::PackListHash(packs)) {
		if (session->SaveRecoveryEnabled()) {
			std::cerr << "live scripting save catalog differs; loading with recovery\n";
			return true;
		}
		if (error != nullptr) {
			*error = "save type catalog or content packs do not match";
		}
		return false;
	}
	return true;
}

void uvsLiveScriptingLoad(XStream &stream) {
	pending_script_state.clear();
	has_pending_script_state = false;
	if (stream.eof()) {
		return;
	}

	const long remaining = stream.size() - stream.tell();
	if (remaining <= 0 || remaining > static_cast<long>(
										  vangers::script::kMaxLiveSaveState + 12 +
										  vangers::script::kLiveSaveFooterSize
									  )) {
		return;
	}
	std::string blob(static_cast<std::size_t>(remaining), '\0');
	if (stream.read(blob.data(), static_cast<unsigned long>(blob.size())) !=
		static_cast<unsigned long>(blob.size())) {
		return;
	}

	bool has_footer = false;
	vangers::script::LiveSaveFooter footer;
	std::string footer_error;
	if (!vangers::script::ReadLiveSaveFooter(blob, &footer, &has_footer, &footer_error)) {
		std::cerr << "live scripting save footer failed: " << footer_error << '\n';
		return;
	}
	if (has_footer) {
		blob.resize(blob.size() - vangers::script::kLiveSaveFooterSize);
	}

	std::string state;
	std::string error;
	if (!vangers::script::DecodeLiveSaveBlob(blob, &state, &error)) {
		return;
	}
	pending_script_state = std::move(state);
	has_pending_script_state = true;

	// A game load recreates all legacy objects. Keep the current VM until the
	// next tick so ItemD.Init() can rebuild scripted device prototypes from its
	// type catalog; the tick then recreates the session and loads this state.
	command_sink.Reset();
	game_physical_sink.Reset();
	session_needs_reload = true;
	pending_tabutask_events.clear();
	dropped_tabutask_events = 0;
	tabutask_error_count = 0;
	actor_ids.clear();
	actors_by_id.clear();
	seen_actors.clear();
	next_actor_id = 1;
	command_error_count = 0;
	disabled = false;
}
