#include "scripted_world_object.h"

#include "../global.h"
#include "../runtime.h"
#include "lang.h"

#include "../3d/3d_math.h"
#include "../3d/3dgraph.h"
#include "../3d/3dobject.h"
#include "../3d/parser.h"

#include "../backg.h"
#include "../common.h"
#include "../sqexp.h"

#include "../actint/item_api.h"
#include "../network.h"
#include "uvsapi.h"

#include "../terra/render.h"
#include "../terra/vmap.h"
#include "../terra/world.h"

#include "../particle/df.h"
#include "../particle/light.h"
#include "../particle/particle.h"
#include "../particle/partmap.h"

#include "hobj.h"
#include "items.h"
#include "mechos.h"
#include "moveland.h"
#include "sensor.h"
#include "../uvs/univang.h"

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
	ScriptedWorldObjectsReset();
	ScriptedWorldVolumesReset();
	ScriptedWorldBulletsReset();
	ScriptedWorldDevicesReset();
}

std::size_t ScriptedWorldCount() {
	return active.size();
}

namespace {

ScriptedWorldTouchFn touch_callback = nullptr;

struct ScriptedSensorOwner: LocationEngine {
	std::uint32_t script_id = 0;
	int kind = 0;

	void Touch(GeneralObject *obj, SensorDataType *p) override {
		(void)p;
		if (touch_callback != nullptr && obj != nullptr) {
			touch_callback(
				kind,
				script_id,
				obj->ID,
				obj->R_curr.x,
				obj->R_curr.y,
				obj->R_curr.z
			);
		}
	}

	void Quant(void) override {}
};

struct ScriptedVolumeRecord {
	SensorDataType *sensor = nullptr;
	ScriptedSensorOwner *owner = nullptr;
	std::uint32_t id = 0;
	ScriptedVolumeKind kind = ScriptedVolumeKind::Sensor;
};

std::vector<ScriptedVolumeRecord> volumes;
constexpr std::size_t kMaxScriptedVolumes = 64;

void RebuildSensorSorted() {
	delete[] SensorSortedData;
	SensorSortedData = nullptr;
	if (SnsTableSize > 0) {
		SensorSortedData = new SensorDataType *[SnsTableSize];
		StaticSort(
			SnsTableSize,
			reinterpret_cast<StaticObject **>(SensorObjectData),
			reinterpret_cast<StaticObject **>(SensorSortedData)
		);
	}
}

ScriptedVolumeRecord *FindVolume(std::uint32_t id, ScriptedVolumeKind kind) {
	for (ScriptedVolumeRecord &volume : volumes) {
		if (volume.id == id && volume.kind == kind) {
			return &volume;
		}
	}
	return nullptr;
}

} // namespace

void ScriptedWorldSetTouchCallback(ScriptedWorldTouchFn callback) {
	touch_callback = callback;
}

bool ScriptedVolumeSpawn(
	const ScriptedVolumeSpawnRequest &request,
	std::string *error
) {
	if (request.radius < 1 || request.radius > 512 || request.height < 1 ||
		request.height > 2048) {
		if (error != nullptr) {
			*error = "scripted volume radius or height is out of range";
		}
		return false;
	}
	if (FindVolume(request.id, request.kind) != nullptr) {
		if (error != nullptr) {
			*error = "scripted volume id is already spawned";
		}
		return false;
	}
	if (volumes.size() >= kMaxScriptedVolumes) {
		if (error != nullptr) {
			*error = "too many scripted touch volumes";
		}
		return false;
	}
	ScriptedSensorOwner *owner = new ScriptedSensorOwner;
	owner->script_id = request.id;
	owner->kind = static_cast<int>(request.kind);
	owner->NetID = 0;
	owner->Type = EngineTypeList::ITEM_GENERATOR;
	owner->Mode = 0;
	owner->NetMode = 0;
	owner->MLLink = nullptr;
	owner->ActivePhase = 0;
	owner->DeactivePhase = 0;
	owner->Enable = 1;
	owner->ActiveTime = 0;
	owner->DeactiveTime = 0;
	owner->CheckIndex = nullptr;
	owner->SoundID = 0;
	owner->HideFlag = 1;
	owner->UpdateFlag = 0;
	owner->R_curr = Vector(request.x, request.y, request.z);
	owner->radius = request.radius;
	owner->TabuUse = 0;

	SensorDataType *sensor = new SensorDataType;
	sensor->GeneralObject::Init();
	sensor->R_curr = Vector(request.x, request.y, request.z);
	sensor->SensorType = SensorTypeList::SENSOR;
	sensor->Mode = 0;
	sensor->Owner = owner;
	sensor->Name = nullptr;
	sensor->Index = 0;
	sensor->TableIndex = SnsTableSize;
	sensor->vData = Vector(0, 0, 0);
	sensor->z0 = request.z - request.height / 2;
	sensor->Power = 0;
	sensor->z1 = request.z + request.height / 2;
	sensor->data5 = 0;
	sensor->data6 = 0;
	sensor->StaticType = StaticObjectType::SENSOR;
	sensor->radius = request.radius;
	sensor->Enable = 1;
	sensor->Status = 0;
	sensor->ID = ID_STATIC;
	cycleTor(sensor->R_curr.x, sensor->R_curr.y);

	SensorDataType **data = new SensorDataType *[SnsTableSize + 1];
	for (int index = 0; index < SnsTableSize; ++index) {
		data[index] = SensorObjectData[index];
	}
	data[SnsTableSize] = sensor;
	delete[] SensorObjectData;
	SensorObjectData = data;
	++SnsTableSize;
	RebuildSensorSorted();

	ScriptedVolumeRecord record;
	record.sensor = sensor;
	record.owner = owner;
	record.id = request.id;
	record.kind = request.kind;
	volumes.push_back(record);
	return true;
}

bool ScriptedVolumeDespawn(
	std::uint32_t id,
	ScriptedVolumeKind kind,
	std::string *error
) {
	(void)error;
	for (std::size_t index = 0; index < volumes.size(); ++index) {
		if (volumes[index].id != id || volumes[index].kind != kind) {
			continue;
		}
		SensorDataType *sensor = volumes[index].sensor;
		ScriptedSensorOwner *owner = volumes[index].owner;
		SensorDataType **data =
			new SensorDataType *[SnsTableSize > 0 ? SnsTableSize - 1 : 0];
		int target = 0;
		for (int source = 0; source < SnsTableSize; ++source) {
			if (SensorObjectData[source] != sensor) {
				data[target++] = SensorObjectData[source];
			}
		}
		delete[] SensorObjectData;
		SensorObjectData = data;
		if (SnsTableSize > 0) {
			--SnsTableSize;
		}
		RebuildSensorSorted();
		delete owner;
		delete sensor;
		volumes.erase(volumes.begin() + static_cast<std::ptrdiff_t>(index));
		return true;
	}
	return true;
}

void ScriptedWorldVolumesReset() {
	while (!volumes.empty()) {
		ScriptedVolumeDespawn(
			volumes.back().id,
			volumes.back().kind,
			nullptr
		);
	}
}

bool ScriptedBulletSpawn(
	const ScriptedBulletSpawnRequest &request,
	std::string *error
) {
	if (GameBulletData == nullptr || GameBulletNum <= 0) {
		if (error != nullptr) {
			*error = "game bullet catalog is not loaded";
		}
		return false;
	}
	int template_index = -1;
	for (int index = 0; index < GameBulletNum; ++index) {
		if (GameBulletData[index].BulletID == request.bullet_id) {
			template_index = index;
			break;
		}
	}
	if (template_index < 0) {
		if (error != nullptr) {
			*error = "unknown scripted bullet template";
		}
		return false;
	}
	BulletObject *bullet = BulletD.CreateBullet();
	if (bullet == nullptr) {
		if (error != nullptr) {
			*error = "bullet pool is exhausted";
		}
		return false;
	}
	Vector from(request.x, request.y, request.z);
	Vector target = from + Vector(512, 0, 0);
	if (ActD.Active != nullptr) {
		target = ActD.Active->R_curr;
	}
	if (getDistX(target.x, from.x) == 0 && getDistY(target.y, from.y) == 0) {
		target.x = XCYCL(from.x + 512);
	}
	bullet->CreateBullet(
		from,
		target,
		nullptr,
		&GameBulletData[template_index],
		nullptr,
		512
	);
	bullet->ScriptedID = static_cast<int>(request.id);
	return true;
}

bool ScriptedBulletDespawn(std::uint32_t id, std::string *error) {
	(void)error;
	for (GeneralObject *object = BulletD.Tail; object != nullptr;
		 object = object->NextTypeList) {
		BulletObject *bullet = static_cast<BulletObject *>(object);
		if (bullet->ScriptedID == static_cast<int>(id)) {
			bullet->Status |= SOBJ_DISCONNECT;
		}
	}
	return true;
}

void ScriptedWorldBulletsReset() {
	for (GeneralObject *object = BulletD.Tail; object != nullptr;
		 object = object->NextTypeList) {
		BulletObject *bullet = static_cast<BulletObject *>(object);
		if (bullet->ScriptedID != 0) {
			bullet->Status |= SOBJ_DISCONNECT;
		}
	}
}

bool ScriptedDeviceSpawn(
	const ScriptedDeviceSpawnRequest &request,
	std::string *error
) {
	if (uvsItemTable == nullptr || ItemD.NumDeviceType <= 0 ||
		ItemD.DeviceTypeData == nullptr) {
		if (error != nullptr) {
			*error = "game device catalog is not loaded";
		}
		return false;
	}
	StuffObject *base = nullptr;
	for (int index = 0; index < ItemD.NumDeviceType; ++index) {
		StuffObject *candidate = ItemD.DeviceTypeData[index];
		if (candidate == nullptr || candidate->uvsDeviceType < 0 ||
			candidate->uvsDeviceType >= MAX_ITEM_TYPE) {
			continue;
		}
		const uvsItemType *item = uvsItemTable[candidate->uvsDeviceType];
		if (item != nullptr && request.template_name == item->name) {
			base = candidate;
			break;
		}
	}
	if (base == nullptr) {
		if (error != nullptr) {
			*error = "unknown scripted device template: " + request.template_name;
		}
		return false;
	}
	const int storage = base->StuffType == DEVICE_ID_GUN
		? ITEM_GUN_DEVICE
		: (base->StuffType == DEVICE_ID_CHANGER ? ITEM_CHANGER : ITEM_OTHER);
	StuffObject *item =
		static_cast<StuffObject *>(ItemD.GetObject(storage));
	if (item == nullptr) {
		if (error != nullptr) {
			*error = "device pool is exhausted";
		}
		return false;
	}
	item->CreateStuff(
		Vector(request.x, request.y, request.z),
		base,
		STUFF_CREATE_NONE
	);
	item->ScriptedID = static_cast<int>(request.id);
	return true;
}

bool ScriptedDeviceDespawn(std::uint32_t id, std::string *error) {
	(void)error;
	for (GeneralObject *object = ItemD.Tail; object != nullptr;
		 object = object->NextTypeList) {
		StuffObject *item = static_cast<StuffObject *>(object);
		if (item->ScriptedID == static_cast<int>(id)) {
			item->Status |= SOBJ_DISCONNECT;
		}
	}
	return true;
}

void ScriptedWorldDevicesReset() {
	for (GeneralObject *object = ItemD.Tail; object != nullptr;
		 object = object->NextTypeList) {
		StuffObject *item = static_cast<StuffObject *>(object);
		if (item->ScriptedID != 0) {
			item->Status |= SOBJ_DISCONNECT;
		}
	}
}

void ScriptedWorldObjectsReset() {
	ClearActive();
	pending.clear();
	current_world = CurrentWorld;
}

} // namespace vangers::uvs
