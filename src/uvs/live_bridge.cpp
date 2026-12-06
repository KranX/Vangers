#include "live_bridge.h"

#include "../actint/credits.h"
#include "../script/live_session.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "live_commands.h"
#include "univang.h"

extern uvsVanger *Gamer;
extern uvsElement *ETail;

namespace {

std::unique_ptr<vangers::script::LiveScriptSession> session;
std::unordered_map<const uvsVanger *, std::uint32_t> actor_ids;
std::unordered_map<std::uint32_t, uvsVanger *> actors_by_id;
std::unordered_set<const uvsVanger *> seen_actors;
std::uint32_t next_actor_id = 1;
int command_error_count = 0;
bool disabled = false;

bool LiveScriptingEnabled() {
	const char *value = std::getenv("VANGERS_LIVE_SCRIPTING");
	return value != nullptr && value[0] != '\0';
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
	if (uvsItemTable == nullptr) {
		return;
	}
	for (listElem *element = vanger->Pitem; element != nullptr; element = element->next) {
		const uvsItem *item = static_cast<const uvsItem *>(element);
		if (item->type < 0 || item->type >= MAX_ITEM_TYPE || uvsItemTable[item->type] == nullptr ||
			uvsItemTable[item->type]->name == nullptr) {
			continue;
		}
		const std::string name = uvsItemTable[item->type]->name;
		actor->inventory.Add(name, 1);
		actor->items.push_back(vangers::core::ItemInstance{name, item->param1, item->param2});
	}
}

void CollectArmor(const uvsVanger *vanger, vangers::core::ActorState *actor) {
	uvsLiveGetArmor(vanger, &actor->armor, &actor->max_armor);
}

vangers::core::ActorState MakeActor(const uvsVanger *vanger) {
	vangers::core::ActorState actor;
	actor.id = ActorId(vanger);
	actor.name = "vanger";
	if (vanger->Pmechos != nullptr && vanger->Pmechos->type >= 0 &&
		vanger->Pmechos->type < MAX_MECHOS_TYPE && uvsMechosTable != nullptr &&
		uvsMechosTable[vanger->Pmechos->type] != nullptr &&
		uvsMechosTable[vanger->Pmechos->type]->name != nullptr) {
		actor.name = uvsMechosTable[vanger->Pmechos->type]->name;
	}
	actor.kind = vanger == Gamer ? "player" : "vanger";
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
	actor.credits = vanger == Gamer ? aciGetCurCredits() : 0;
	if (vanger->Pmechos != nullptr) {
		actor.mech_type = vanger->Pmechos->type;
	}
	CollectArmor(vanger, &actor);
	CollectInventory(vanger, &actor);
	seen_actors.insert(vanger);
	return actor;
}

std::vector<vangers::core::ActorState> CollectActors() {
	std::vector<vangers::core::ActorState> actors;
	seen_actors.clear();
	actors_by_id.clear();

	for (uvsElement *element = ETail; element != nullptr; element = element->enext) {
		if (element->type != UVS_OBJECT::VANGER) {
			continue;
		}
		uvsVanger *vanger = static_cast<uvsVanger *>(element);
		if (seen_actors.find(vanger) != seen_actors.end()) {
			continue;
		}
		vangers::core::ActorState actor = MakeActor(vanger);
		actors_by_id[actor.id] = vanger;
		actors.push_back(std::move(actor));
	}
	if (Gamer != nullptr && seen_actors.find(Gamer) == seen_actors.end()) {
		vangers::core::ActorState actor = MakeActor(Gamer);
		actors_by_id[actor.id] = Gamer;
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
		}
		if (error != nullptr) {
			*error = "unknown live command";
		}
		return false;
	}
};

UvsLiveCommandSink command_sink;

bool StartSession() {
	const char *root = std::getenv("VANGERS_LIVE_SCRIPT_ROOT");
	const char *data_root = std::getenv("VANGERS_LIVE_DATA_ROOT");
	session = std::make_unique<vangers::script::LiveScriptSession>(
		root != nullptr && root[0] != '\0' ? root : "scripts",
		data_root != nullptr && data_root[0] != '\0' ? data_root : ""
	);
	std::string error;
	if (!session->Initialize(&error)) {
		std::cerr << "live scripting init failed: " << error << '\n';
		session.reset();
		disabled = true;
		return false;
	}
	session->SetCommandSink(&command_sink);
	return true;
}

} // namespace

void uvsLiveScriptingTick(std::uint64_t tick) {
	if (disabled || !LiveScriptingEnabled()) {
		return;
	}
	if (session == nullptr && !StartSession()) {
		return;
	}

	std::string error;
	if (!session->SetActors(CollectActors(), &error) || !session->Tick(tick, &error)) {
		std::cerr << "live scripting tick failed: " << error << '\n';
		session.reset();
		disabled = true;
		return;
	}

	for (const auto &result : session->CommandResults()) {
		if (!result.applied && command_error_count < 20) {
			std::cerr << "live command rejected: " << result.error << '\n';
			++command_error_count;
		}
	}
}
