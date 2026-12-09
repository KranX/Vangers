#include "scripted_world_object.h"

#include "../global.h"
#include "../runtime.h"
#include "lang.h"

#include "../3d/3d_math.h"
#include "../3d/3dgraph.h"
#include "../3d/3dobject.h"
#include "../3d/parser.h"

#include "../actint/item_api.h"
#include "../network.h"
#include "uvsapi.h"

#include "../terra/render.h"
#include "../terra/vmap.h"
#include "../terra/world.h"

#include "hobj.h"
#include "mechos.h"

#include <map>
#include <utility>
#include <vector>

namespace vangers::uvs {
namespace {

struct ScriptedWorldObject: Object {
	std::uint32_t script_id = 0;
	int world = 0;

	void Quant(void) override {
		GetVisible();
		if (Visibility == VISIBLE) {
			update_coord();
		}
	}

	void DrawQuant(void) override {
		draw();
	}
};

struct PendingSpawn {
	ScriptedWorldSpawnRequest request;
	int world = 0;
};

std::map<std::uint32_t, PendingSpawn> pending;
std::vector<ScriptedWorldObject *> active;
int current_world = 0;

constexpr std::size_t kMaxScriptedWorldObjects = 64;

bool FindModel(const std::string &name, int *model_id, std::string *error) {
	if (ModelD.MaxModel <= 0 || ModelD.NameData == nullptr) {
		if (error != nullptr) {
			*error = "game model catalog is not loaded";
		}
		return false;
	}
	if (name.empty()) {
		if (error != nullptr) {
			*error = "scripted object model is empty";
		}
		return false;
	}
	for (int index = 0; index < ModelD.MaxModel; ++index) {
		if (ModelD.NameData[index] != nullptr &&
			name == ModelD.NameData[index]) {
			*model_id = index;
			return true;
		}
	}
	if (error != nullptr) {
		*error = "unknown scripted object model: " + name;
	}
	return false;
}

ScriptedWorldObject *FindActive(std::uint32_t id) {
	for (ScriptedWorldObject *object : active) {
		if (object->script_id == id) {
			return object;
		}
	}
	return nullptr;
}

void RemoveActive(ScriptedWorldObject *object) {
	for (std::size_t index = 0; index < active.size(); ++index) {
		if (active[index] == object) {
			active.erase(active.begin() + static_cast<std::ptrdiff_t>(index));
			break;
		}
	}
	GameD.DisconnectBaseList(object);
	delete object;
}

void ClearActive() {
	for (ScriptedWorldObject *object : active) {
		GameD.DisconnectBaseList(object);
		delete object;
	}
	active.clear();
}

bool CreateObject(const PendingSpawn &spawn, std::string *error) {
	int model_id = -1;
	if (!FindModel(spawn.request.model, &model_id, error)) {
		return false;
	}
	if (FindActive(spawn.request.id) != nullptr) {
		if (error != nullptr) {
			*error = "scripted object id is already rendered";
		}
		return false;
	}
	ScriptedWorldObject *object = new ScriptedWorldObject;
	object->Storage = nullptr;
	object->Cluster = nullptr;
	object->ObjectHeap = nullptr;
	object->NextTypeList = nullptr;
	object->PrevTypeList = nullptr;
	object->NextBaseList = nullptr;
	object->PrevBaseList = nullptr;
	object->NextViewList = nullptr;
	object->PrevViewList = nullptr;
	*static_cast<Object *>(object) =
		ModelD.ActiveModel(static_cast<char>(model_id));
	object->ID = ID_STATIC;
	object->Status = 0;
	object->script_id = spawn.request.id;
	object->world = spawn.world;
	object->R_curr =
		Vector(spawn.request.x, spawn.request.y, spawn.request.z);
	cycleTor(object->R_curr.x, object->R_curr.y);
	object->set_active(0);
	object->set_3D(
		SET_3D_DIRECT_PLACE,
		object->R_curr.x,
		object->R_curr.y,
		object->R_curr.z,
		0,
		0,
		0
	);
	object->GetVisible();
	object->update_coord();
	GameD.ConnectBaseList(object);
	active.push_back(object);
	return true;
}

void RestoreCurrentWorld() {
	for (const auto &entry : pending) {
		if (entry.second.world == current_world) {
			CreateObject(entry.second, nullptr);
		}
	}
}

} // namespace

bool ScriptedWorldSpawn(const ScriptedWorldSpawnRequest &request, std::string *error) {
	int model_id = -1;
	if (!FindModel(request.model, &model_id, error)) {
		return false;
	}
	(void)model_id;
	if (pending.find(request.id) != pending.end()) {
		if (error != nullptr) {
			*error = "scripted object id is already spawned";
		}
		return false;
	}
	if (pending.size() >= kMaxScriptedWorldObjects) {
		if (error != nullptr) {
			*error = "too many rendered scripted objects";
		}
		return false;
	}
	PendingSpawn spawn;
	spawn.request = request;
	spawn.world = CurrentWorld;
	pending.emplace(request.id, spawn);
	if (spawn.world != current_world) {
		return true;
	}
	if (!CreateObject(spawn, error)) {
		pending.erase(request.id);
		return false;
	}
	return true;
}

bool ScriptedWorldDespawn(std::uint32_t id, std::string *error) {
	(void)error;
	pending.erase(id);
	if (ScriptedWorldObject *object = FindActive(id)) {
		RemoveActive(object);
	}
	return true;
}

void ScriptedWorldQuant() {
	if (current_world != CurrentWorld) {
		ClearActive();
		current_world = CurrentWorld;
		RestoreCurrentWorld();
	}
	for (ScriptedWorldObject *object : active) {
		object->Quant();
	}
}

void ScriptedWorldReset() {
	ClearActive();
	pending.clear();
	current_world = CurrentWorld;
}

std::size_t ScriptedWorldCount() {
	return active.size();
}

} // namespace vangers::uvs
