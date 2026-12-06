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

#include "univang.h"

extern uvsVanger *Gamer;
extern uvsElement *ETail;

namespace {

std::unique_ptr<vangers::script::LiveScriptSession> session;
std::unordered_map<const uvsVanger *, std::uint32_t> actor_ids;
std::unordered_set<const uvsVanger *> seen_actors;
std::uint32_t next_actor_id = 1;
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

void CollectInventory(const uvsVanger *vanger, vangers::core::Inventory *inventory) {
	if (uvsItemTable == nullptr) {
		return;
	}
	for (listElem *element = vanger->Pitem; element != nullptr; element = element->next) {
		const uvsItem *item = static_cast<const uvsItem *>(element);
		if (item->type < 0 || item->type >= MAX_ITEM_TYPE || uvsItemTable[item->type] == nullptr ||
			uvsItemTable[item->type]->name == nullptr) {
			continue;
		}
		inventory->Add(uvsItemTable[item->type]->name, 1);
	}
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
	actor.armor = 0;
	actor.credits = vanger == Gamer ? aciGetCurCredits() : 0;
	CollectInventory(vanger, &actor.inventory);
	seen_actors.insert(vanger);
	return actor;
}

std::vector<vangers::core::ActorState> CollectActors() {
	std::vector<vangers::core::ActorState> actors;
	seen_actors.clear();

	for (uvsElement *element = ETail; element != nullptr; element = element->enext) {
		if (element->type != UVS_OBJECT::VANGER) {
			continue;
		}
		const uvsVanger *vanger = static_cast<const uvsVanger *>(element);
		if (seen_actors.find(vanger) != seen_actors.end()) {
			continue;
		}
		actors.push_back(MakeActor(vanger));
	}
	if (Gamer != nullptr && seen_actors.find(Gamer) == seen_actors.end()) {
		actors.push_back(MakeActor(Gamer));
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

bool StartSession() {
	const char *root = std::getenv("VANGERS_LIVE_SCRIPT_ROOT");
	session = std::make_unique<vangers::script::LiveScriptSession>(
		root != nullptr && root[0] != '\0' ? root : "scripts"
	);
	std::string error;
	if (!session->Initialize(&error)) {
		std::cerr << "live scripting init failed: " << error << '\n';
		session.reset();
		disabled = true;
		return false;
	}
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
	}
}
