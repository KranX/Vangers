#include "scripted_world_object.h"

#include "../global.h"
#include "../runtime.h"
#include "lang.h"

#include "../3d/3d_math.h"
#include "../3d/3dgraph.h"
#include "../3d/3dobject.h"
#include "../3d/parser.h"

#include "../core/sensor_rules.h"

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

#include "../uvs/univang.h"
#include "hobj.h"
#include "items.h"
#include "mechos.h"
#include "moveland.h"
#include "sensor.h"

#include <cmath>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

extern listElem *EscaveTail;
extern listElem *SpotTail;

// In-world text uses the actint fonts loaded by the game itself; the UI
// HFntTable is only initialized for the screen/menu layer and is null here.
void aOutText32clip(int x, int y, int color, void *text, int font, int hspace, int vspace);

namespace vangers::uvs {
namespace {

struct ScriptedWorldObject: Object {
	std::uint32_t script_id = 0;
	int world = 0;
	std::string label;

	void Quant(void) override {
		GetVisible();
		if (Visibility == VISIBLE) {
			update_coord();
		}
	}

	void DrawQuant(void) override {
		draw();
		if (Visibility == VISIBLE) {
			DrawLabel();
		}
	}

	void DrawLabel(void) const;
};

struct PendingSpawn {
	ScriptedWorldSpawnRequest request;
	int world = 0;
};

std::map<std::uint32_t, PendingSpawn> pending;
std::vector<ScriptedWorldObject *> active;
int current_world = 0;

constexpr std::size_t kMaxScriptedWorldObjects = 64;

void DrawLabelText(const std::string &text, int x, int y) {
	if (text.empty()) {
		return;
	}
	// The world renderer leaves XGR_CLIP_PUTSPR active, where XGR_SetPixel
	// trusts its coordinates. A label that scrolls off screen would then write
	// outside the framebuffer, so clip explicitly like the player-name labels.
	const int clip_mode = XGR_Obj.ClipMode;
	const int clip_left = XGR_Obj.clipLeft;
	const int clip_top = XGR_Obj.clipTop;
	const int clip_right = XGR_Obj.clipRight;
	const int clip_bottom = XGR_Obj.clipBottom;
	XGR_SetClipMode(XGR_CLIP_ALL);
	XGR_SetClip(UcutLeft, VcutUp, UcutRight, VcutDown);
	::aOutText32clip(
		x,
		y,
		165 | (2 << 16),
		const_cast<char *>(text.c_str()),
		0,
		0,
		0
	);
	XGR_SetClip(clip_left, clip_top, clip_right, clip_bottom);
	XGR_SetClipMode(clip_mode);
}

bool FindModel(const std::string &name, int *model_id, std::string *error) {
	if (vangers::legacy::model_dispatcher().MaxModel <= 0 || vangers::legacy::model_dispatcher().NameData == nullptr) {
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
	for (int index = 0; index < vangers::legacy::model_dispatcher().MaxModel; ++index) {
		if (vangers::legacy::model_dispatcher().NameData[index] != nullptr && name == vangers::legacy::model_dispatcher().NameData[index]) {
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
	vangers::legacy::game_dispatcher().DisconnectBaseList(object);
	delete object;
}

void ClearActive() {
	for (ScriptedWorldObject *object : active) {
		vangers::legacy::game_dispatcher().DisconnectBaseList(object);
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
	*static_cast<Object *>(object) = vangers::legacy::model_dispatcher().ActiveModel(static_cast<char>(model_id));
	object->ID = ID_STATIC;
	object->Status = 0;
	object->script_id = spawn.request.id;
	object->world = spawn.world;
	object->label = spawn.request.label;
	if (spawn.request.scale_percent > 0 && spawn.request.scale_percent != 100) {
		const double scale = static_cast<double>(spawn.request.scale_percent) / 100.0;
		object->scale_size *= scale;
		object->original_scale_size *= scale;
	}
	object->R_curr = Vector(spawn.request.x, spawn.request.y, spawn.request.z);
	cycleTor(object->R_curr.x, object->R_curr.y);
	object->set_active(0);
	// A fixed z is ambiguous: on uneven terrain the object may end up buried
	// under the surface and thus invisible. Measure the ground at the spawn
	// point and hover the requested z above it instead.
	object->set_3D(
		SET_3D_TO_THE_LOWER_LEVEL,
		object->R_curr.x,
		object->R_curr.y,
		0,
		spawn.request.z,
		0,
		0
	);
	object->GetVisible();
	object->update_coord();
	vangers::legacy::game_dispatcher().ConnectBaseList(object);
	active.push_back(object);
	return true;
}

void ScriptedWorldObject::DrawLabel(void) const {
	if (label.empty()) {
		return;
	}
	DrawLabelText(label, R_scr.x + 8, R_scr.y - 28);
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
	spawn.world = vangers::legacy::current_world();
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
	if (current_world != vangers::legacy::current_world()) {
		ClearActive();
		current_world = vangers::legacy::current_world();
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
			touch_callback(kind, script_id, obj->ID, obj->R_curr.x, obj->R_curr.y, obj->R_curr.z);
		}
	}

	void Quant(void) override {}
};

// Rich scripted engine: a door/cyclic state machine backed by a real
// MobileLocation. The legacy StaticQuant/MLquant loops animate and render the
// model; this driver owns only the state transitions and save state.
struct ScriptedEngine: LocationEngine {
	std::uint32_t script_id = 0;
	int scripted_mode = kScriptedEngineModeDoor;
	int TouchFlag = 0;
	int ProcessFlag = 0;
	int LockFlag = 0;
	int Time = 0;

	void Touch(GeneralObject *obj, SensorDataType *p) override;
	void Quant(void) override;
};

void ScriptedEngine::Touch(GeneralObject *obj, SensorDataType *p) {
	(void)p;
	if (touch_callback != nullptr && obj != nullptr) {
		touch_callback(
			static_cast<int>(ScriptedVolumeKind::Engine),
			script_id,
			obj->ID,
			obj->R_curr.x,
			obj->R_curr.y,
			obj->R_curr.z
		);
	}
	if (scripted_mode == kScriptedEngineModeDoor && Enable && MLLink != nullptr &&
		!MLLink->frozen) {
		++TouchFlag;
	}
}

void ScriptedEngine::Quant(void) {
	if (MLLink == nullptr) {
		return;
	}
	HideFlag = 0;
	if (scripted_mode == kScriptedEngineModeCyclic) {
		if (MLLink->frozen || !MLLink->isGoFinish()) {
			return;
		}
		const vangers::core::CyclicTransition transition =
			vangers::core::TickCyclic(Mode, Time, DeactiveTime, ActiveTime, vangers::legacy::game_time_coeff());
		Mode = transition.mode;
		Time = transition.time;
		if (transition.activate) {
			MLLink->goKeyPhase(ActivePhase);
		}
		if (transition.deactivate) {
			MLLink->goKeyPhase(DeactivePhase);
		}
		if (transition.sound) {
			SoundEvent();
		}
		return;
	}

	const vangers::core::DoorTransition transition = vangers::core::TickDoor(
		MLLink->frozen != 0,
		MLLink->isGoFinish() != 0,
		Mode,
		LockFlag,
		Time,
		ProcessFlag != 0,
		TouchFlag
	);
	if (transition.activate) {
		MLLink->goKeyPhase(ActivePhase);
	}
	if (transition.deactivate || transition.reset) {
		MLLink->goKeyPhase(DeactivePhase);
	}
	Mode = transition.mode;
	Time = transition.time;
	ProcessFlag = transition.process_flag ? 1 : 0;
	if (transition.clear_touch) {
		TouchFlag = 0;
	}
	if (transition.sound) {
		SoundEvent();
	}
}

int ScriptedEngineTicks(int seconds);

// Scripted elevator attached to an existing town EnterCenter. It reuses the
// legacy ExternalSensor/ExternalMode teleport path and only owns the model,
// trigger sensor and center-list entry.
struct ScriptedElevator: ElevatorEngine {
	std::uint32_t script_id = 0;
	int scripted_sensor_type = SensorTypeList::ESCAVE;
	int scripted_time = 0;

	void Touch(GeneralObject *obj, SensorDataType *p) override;
	void Quant(void) override;
	void Active(void) override;
};

void ScriptedElevator::Touch(GeneralObject *obj, SensorDataType *p) {
	(void)p;
	if (touch_callback != nullptr && obj != nullptr) {
		touch_callback(
			static_cast<int>(ScriptedVolumeKind::Engine),
			script_id,
			obj->ID,
			obj->R_curr.x,
			obj->R_curr.y,
			obj->R_curr.z
		);
	}
	if (UseFlag) {
		ActionFlag = 1;
	}
}

void ScriptedElevator::Active(void) {
	UseFlag = 1;
	ActionFlag = 0;
	scripted_time = ScriptedEngineTicks(DeactiveTime);
	if (ActionLink != nullptr) {
		ActionLink->Enable = 0;
	}
	if (MLLink != nullptr) {
		MLLink->goKeyPhase(ActivePhase);
	}
}

void ScriptedElevator::Quant(void) {
	if (scripted_time > 0) {
		--scripted_time;
		if (scripted_time == 0 && ActionLink != nullptr) {
			ActionLink->Enable = 1;
		}
	}
	if (UseFlag && ActionFlag) {
		if (Owner != nullptr) {
			bool present = false;
			for (int index = 0; index < Owner->NumEnter; ++index) {
				if (Owner->Data[index] == this) {
					present = true;
					break;
				}
			}
			if (!present && Owner->NumEnter < Owner->MaxEnter) {
				Owner->PutCenter(this);
			}
		}
		UseFlag = 0;
		ActionFlag = 0;
		if (ActionLink != nullptr) {
			ActionLink->Enable = 1;
		}
		if (MLLink != nullptr) {
			MLLink->goKeyPhase(DeactivePhase);
		}
	}
}

struct ScriptedVolumeRecord {
	SensorDataType *sensor = nullptr;
	LocationEngine *owner = nullptr;
	std::uint32_t id = 0;
	ScriptedVolumeKind kind = ScriptedVolumeKind::Sensor;
	ScriptedEngine *engine = nullptr;
	ScriptedElevator *elevator = nullptr;
	MobileLocation *ml = nullptr;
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

int ScriptedEngineTicks(int seconds) {
	if (seconds <= 0) {
		return 1;
	}
	const int ticks = static_cast<int>(std::round(seconds * 30.0 * vangers::legacy::game_time_coeff()));
	return ticks > 0 ? ticks : 1;
}

MobileLocation *
CreateEngineModel(const std::string &name, int x, int y, std::uint32_t id, std::string *error) {
	MobileLocation *base = FindMobileLocation(const_cast<char *>(name.c_str()));
	if (base != nullptr) {
		const std::string clone_name = "SE" + std::to_string(id);
		MobileLocation *clone =
			base->cloning(getDistX(x, base->x0), getDistY(y, base->y0), clone_name.c_str());
		if (clone == nullptr && error != nullptr) {
			*error = "failed to clone engine model: " + name;
		}
		return clone;
	}

	std::string file = name;
	if (file.size() > 4 && file.compare(file.size() - 4, 4, ".vot") == 0) {
		file.resize(file.size() - 4);
	}
	if (file.empty()) {
		if (error != nullptr) {
			*error = "engine model name is empty";
		}
		return nullptr;
	}
	XBuffer buf;
	buf < "data.vot/" < file.c_str() < ".vot";
	XStream probe;
	if (!probe.open(GetTargetName(buf.GetBuf()), XS_IN)) {
		if (error != nullptr) {
			*error = "unknown engine model: " + name;
		}
		return nullptr;
	}
	char sign[3] = {};
	probe.read(sign, 3);
	probe.close();
	if (std::memcmp(sign, "ML3", 3) != 0) {
		if (error != nullptr) {
			*error = "invalid engine model: " + name;
		}
		return nullptr;
	}
	MobileLocation *ml = new MobileLocation;
	ml->load(const_cast<char *>(file.c_str()), 0);
	ml->dx = getDistX(x, ml->x0);
	ml->dy = getDistY(y, ml->y0);
	return ml;
}

void AddMobileLocation(MobileLocation *ml) {
	MobileLocation **table = new MobileLocation *[MLTableSize + 1];
	for (int index = 0; index < MLTableSize; ++index) {
		table[index] = MLTable[index];
	}
	table[MLTableSize] = ml;
	delete[] MLTable;
	MLTable = table;
	++MLTableSize;
}

void RemoveMobileLocation(MobileLocation *ml) {
	for (int index = 0; index < MLTableSize; ++index) {
		if (MLTable[index] != ml) {
			continue;
		}
		const int remaining = MLTableSize - 1;
		MobileLocation **table = remaining > 0 ? new MobileLocation *[remaining] : nullptr;
		int target = 0;
		for (int source = 0; source < MLTableSize; ++source) {
			if (MLTable[source] != ml) {
				table[target++] = MLTable[source];
			}
		}
		delete[] MLTable;
		MLTable = table;
		MLTableSize = remaining;
		return;
	}
}

void AddLocationEngine(LocationEngine *engine) {
	LocationEngine **data = new LocationEngine *[NumLocation + 1];
	for (int index = 0; index < NumLocation; ++index) {
		data[index] = LocationData[index];
	}
	data[NumLocation] = engine;
	delete[] LocationData;
	LocationData = data;
	++NumLocation;
}

void RemoveLocationEngine(LocationEngine *engine) {
	for (int index = 0; index < NumLocation; ++index) {
		if (LocationData[index] != engine) {
			continue;
		}
		const int remaining = NumLocation - 1;
		LocationEngine **data = remaining > 0 ? new LocationEngine *[remaining] : nullptr;
		int target = 0;
		for (int source = 0; source < NumLocation; ++source) {
			if (LocationData[source] != engine) {
				data[target++] = LocationData[source];
			}
		}
		delete[] LocationData;
		LocationData = data;
		NumLocation = remaining;
		return;
	}
}

SensorDataType *
CreateTouchSensor(const ScriptedVolumeSpawnRequest &request, LocationEngine *owner) {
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
	return sensor;
}

void DestroyTouchSensor(SensorDataType *sensor) {
	SensorDataType **data = new SensorDataType *[SnsTableSize > 0 ? SnsTableSize - 1 : 0];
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
	delete sensor;
}

bool CenterHasElevator(EnterCenter *center, EnterEngine *engine) {
	if (center == nullptr || engine == nullptr) {
		return false;
	}
	for (int index = 0; index < center->NumEnter; ++index) {
		if (center->Data[index] == engine) {
			return true;
		}
	}
	return false;
}

bool AttachScriptedElevator(EnterCenter *center, ScriptedElevator *engine) {
	if (center == nullptr || engine == nullptr) {
		return false;
	}
	const int old_max = center->MaxEnter;
	const int old_num = center->NumEnter;
	if (old_max < 0 || old_num < 0 || old_num > old_max) {
		return false;
	}
	EnterEngine **data = new EnterEngine *[old_max + 1];
	EnterEngine **list = new EnterEngine *[old_max + 1];
	for (int index = 0; index < old_num; ++index) {
		data[index] = center->Data[index];
	}
	data[old_num] = engine;
	for (int index = old_num; index < old_max; ++index) {
		data[index + 1] = center->Data[index];
	}
	for (int index = 0; index < old_max; ++index) {
		list[index] = center->ListData[index];
	}
	list[old_max] = engine;
	delete[] center->Data;
	delete[] center->ListData;
	center->Data = data;
	center->ListData = list;
	center->MaxEnter = old_max + 1;
	center->NumEnter = old_num + 1;
	return true;
}

void DetachScriptedElevator(EnterCenter *center, ScriptedElevator *engine) {
	if (center == nullptr || engine == nullptr) {
		return;
	}
	int data_index = -1;
	for (int index = 0; index < center->NumEnter; ++index) {
		if (center->Data[index] == engine) {
			data_index = index;
			break;
		}
	}
	int list_index = -1;
	for (int index = 0; index < center->MaxEnter; ++index) {
		if (center->ListData[index] == engine) {
			list_index = index;
			break;
		}
	}
	if (data_index < 0 && list_index < 0) {
		return;
	}
	const int new_max = center->MaxEnter - (list_index >= 0 ? 1 : 0);
	const int new_num = center->NumEnter - (data_index >= 0 ? 1 : 0);
	EnterEngine **data = new_max > 0 ? new EnterEngine *[new_max] : nullptr;
	EnterEngine **list = new_max > 0 ? new EnterEngine *[new_max] : nullptr;
	int target = 0;
	for (int index = 0; index < center->NumEnter; ++index) {
		if (index != data_index) {
			data[target++] = center->Data[index];
		}
	}
	target = 0;
	for (int index = 0; index < center->MaxEnter; ++index) {
		if (index != list_index) {
			list[target++] = center->ListData[index];
		}
	}
	delete[] center->Data;
	delete[] center->ListData;
	center->Data = data;
	center->ListData = list;
	center->MaxEnter = new_max > 0 ? new_max : 0;
	center->NumEnter = new_num > 0 ? new_num : 0;
}

bool SpawnScriptedElevator(const ScriptedVolumeSpawnRequest &request, std::string *error) {
	if (request.town.empty()) {
		if (error != nullptr) {
			*error = "scripted elevator town is empty";
		}
		return false;
	}
	uvsEscave *escave = nullptr;
	for (listElem *entry = EscaveTail; entry != nullptr; entry = entry->next) {
		uvsEscave *candidate = static_cast<uvsEscave *>(entry);
		if (candidate->name != nullptr && request.town == candidate->name) {
			escave = candidate;
			break;
		}
	}
	uvsSpot *spot = nullptr;
	if (escave == nullptr) {
		for (listElem *entry = SpotTail; entry != nullptr; entry = entry->next) {
			uvsSpot *candidate = static_cast<uvsSpot *>(entry);
			if (candidate->name != nullptr && request.town == candidate->name) {
				spot = candidate;
				break;
			}
		}
	}
	if (escave == nullptr && spot == nullptr) {
		if (error != nullptr) {
			*error = "unknown scripted elevator town: " + request.town;
		}
		return false;
	}
	uvsWorld *current_world = vangers::legacy::world_table()[vangers::legacy::current_world()];
	if ((escave != nullptr && escave->Pworld != current_world) ||
		(spot != nullptr && spot->Pworld != current_world)) {
		if (error != nullptr) {
			*error = "scripted elevator town is not in the current world: " + request.town;
		}
		return false;
	}
	uvsTarget *target =
		escave != nullptr ? static_cast<uvsTarget *>(escave) : static_cast<uvsTarget *>(spot);
	EnterCenter *center = target->unitPtr.EnterT;
	if (center == nullptr) {
		if (error != nullptr) {
			*error = "scripted elevator town has no enter center: " + request.town;
		}
		return false;
	}

	MobileLocation *ml = nullptr;
	if (!request.model.empty()) {
		ml = CreateEngineModel(request.model, request.x, request.y, request.id, error);
		if (ml == nullptr) {
			return false;
		}
		AddMobileLocation(ml);
		ml->setPhase(request.deactive_phase, 0);
	}

	ScriptedElevator *engine = new ScriptedElevator;
	engine->script_id = request.id;
	engine->scripted_sensor_type =
		escave != nullptr ? SensorTypeList::ESCAVE : SensorTypeList::SPOT;
	engine->scripted_time = 0;
	engine->NetID = 0;
	engine->Type = EngineTypeList::ELEVATOR;
	engine->Mode = EngineModeList::WAIT;
	engine->NetMode = engine->Mode;
	engine->MLLink = ml;
	engine->ActivePhase = request.active_phase;
	engine->DeactivePhase = request.deactive_phase;
	engine->Enable = 1;
	engine->ActiveTime = request.open_time;
	engine->DeactiveTime = request.close_time;
	engine->CheckIndex = nullptr;
	engine->SoundID = request.sound_id;
	engine->HideFlag = 1;
	engine->UpdateFlag = 0;
	engine->R_curr = Vector(request.x, request.y, request.z);
	engine->radius = request.radius;
	engine->TabuUse = 0;
	engine->UseFlag = 0;
	engine->ActionFlag = 0;
	engine->DoorLink = nullptr;
	engine->DoorName = nullptr;
	engine->Owner = center;

	SensorDataType *sensor = CreateTouchSensor(request, engine);
	sensor->SensorType = engine->scripted_sensor_type;
	engine->ActionLink = sensor;
	if (!AttachScriptedElevator(center, engine)) {
		DestroyTouchSensor(sensor);
		if (ml != nullptr) {
			RemoveMobileLocation(ml);
			delete ml;
		}
		delete engine;
		if (error != nullptr) {
			*error = "scripted elevator enter center is full";
		}
		return false;
	}
	AddLocationEngine(engine);

	ScriptedVolumeRecord record;
	record.sensor = sensor;
	record.owner = engine;
	record.id = request.id;
	record.kind = ScriptedVolumeKind::Engine;
	record.elevator = engine;
	record.ml = ml;
	volumes.push_back(record);
	return true;
}

void DestroyScriptedElevator(ScriptedVolumeRecord &record) {
	DestroyTouchSensor(record.sensor);
	DetachScriptedElevator(record.elevator->Owner, record.elevator);
	RemoveLocationEngine(record.elevator);
	if (record.ml != nullptr) {
		RemoveMobileLocation(record.ml);
		delete record.ml;
	}
	delete record.elevator;
	record.sensor = nullptr;
	record.owner = nullptr;
	record.elevator = nullptr;
	record.ml = nullptr;
}

bool SpawnRichEngine(const ScriptedVolumeSpawnRequest &request, std::string *error) {
	if (request.engine_mode != kScriptedEngineModeDoor &&
		request.engine_mode != kScriptedEngineModeCyclic) {
		if (error != nullptr) {
			*error = "scripted engine mode is out of range";
		}
		return false;
	}
	if (request.active_phase < 0 || request.active_phase > 3 || request.deactive_phase < 0 ||
		request.deactive_phase > 3) {
		if (error != nullptr) {
			*error = "scripted engine phase is out of range";
		}
		return false;
	}
	if (request.open_time < 0 || request.open_time > 60 || request.close_time < 0 ||
		request.close_time > 60) {
		if (error != nullptr) {
			*error = "scripted engine time is out of range";
		}
		return false;
	}
	if (request.sound_id < 0 || request.sound_id > 7 || request.lock_flag < 0 ||
		request.lock_flag > 3) {
		if (error != nullptr) {
			*error = "scripted engine sound or lock is out of range";
		}
		return false;
	}

	MobileLocation *ml = CreateEngineModel(request.model, request.x, request.y, request.id, error);
	if (ml == nullptr) {
		return false;
	}
	AddMobileLocation(ml);
	ml->setPhase(request.deactive_phase, 0);

	ScriptedEngine *engine = new ScriptedEngine;
	engine->script_id = request.id;
	engine->scripted_mode = request.engine_mode;
	engine->NetID = 0;
	engine->Type = request.engine_mode == kScriptedEngineModeCyclic ? EngineTypeList::CYCLIC
																	: EngineTypeList::DOOR;
	engine->Mode = request.engine_mode == kScriptedEngineModeCyclic ? EngineModeList::SEND_PROCESS
																	: EngineModeList::WAIT;
	engine->NetMode = engine->Mode;
	engine->MLLink = ml;
	engine->ActivePhase = request.active_phase;
	engine->DeactivePhase = request.deactive_phase;
	engine->Enable = 1;
	engine->ActiveTime = ScriptedEngineTicks(request.open_time);
	engine->DeactiveTime = ScriptedEngineTicks(request.close_time);
	engine->CheckIndex = nullptr;
	engine->SoundID = request.sound_id;
	engine->HideFlag = 1;
	engine->UpdateFlag = 0;
	engine->R_curr = Vector(request.x, request.y, request.z);
	engine->radius = request.radius;
	engine->TabuUse = 0;
	engine->TouchFlag = 0;
	engine->ProcessFlag = 0;
	engine->LockFlag = request.lock_flag;
	engine->Time = 0;

	SensorDataType *sensor = CreateTouchSensor(request, engine);
	AddLocationEngine(engine);

	ScriptedVolumeRecord record;
	record.sensor = sensor;
	record.owner = engine;
	record.id = request.id;
	record.kind = ScriptedVolumeKind::Engine;
	record.engine = engine;
	record.ml = ml;
	volumes.push_back(record);
	return true;
}

void DestroyRichEngine(ScriptedVolumeRecord &record) {
	DestroyTouchSensor(record.sensor);
	RemoveLocationEngine(record.engine);
	RemoveMobileLocation(record.ml);
	delete record.ml;
	delete record.engine;
	record.sensor = nullptr;
	record.owner = nullptr;
	record.engine = nullptr;
	record.ml = nullptr;
}

void AppendEngineU8(std::string *data, std::uint8_t value) {
	data->push_back(static_cast<char>(value));
}

void AppendEngineU32(std::string *data, std::uint32_t value) {
	data->append(reinterpret_cast<const char *>(&value), sizeof(value));
}

bool ReadEngineU8(std::string_view data, std::size_t *offset, std::uint8_t *value) {
	if (*offset + 1 > data.size()) {
		return false;
	}
	*value = static_cast<std::uint8_t>(data[*offset]);
	++*offset;
	return true;
}

bool ReadEngineU32(std::string_view data, std::size_t *offset, std::uint32_t *value) {
	if (*offset + sizeof(*value) > data.size()) {
		return false;
	}
	std::memcpy(value, data.data() + *offset, sizeof(*value));
	*offset += sizeof(*value);
	return true;
}

} // namespace

void ScriptedWorldSetTouchCallback(ScriptedWorldTouchFn callback) {
	touch_callback = callback;
}

bool ScriptedVolumeSpawn(const ScriptedVolumeSpawnRequest &request, std::string *error) {
	if (request.radius < 1 || request.radius > 512 || request.height < 1 || request.height > 2048) {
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
	if (request.kind == ScriptedVolumeKind::Engine) {
		if (request.engine_mode == kScriptedEngineModeElevator) {
			return SpawnScriptedElevator(request, error);
		}
		if (!request.model.empty()) {
			return SpawnRichEngine(request, error);
		}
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

	SensorDataType *sensor = CreateTouchSensor(request, owner);

	ScriptedVolumeRecord record;
	record.sensor = sensor;
	record.owner = owner;
	record.id = request.id;
	record.kind = request.kind;
	volumes.push_back(record);
	return true;
}

bool ScriptedVolumeDespawn(std::uint32_t id, ScriptedVolumeKind kind, std::string *error) {
	(void)error;
	for (std::size_t index = 0; index < volumes.size(); ++index) {
		if (volumes[index].id != id || volumes[index].kind != kind) {
			continue;
		}
		if (volumes[index].elevator != nullptr) {
			DestroyScriptedElevator(volumes[index]);
		} else if (volumes[index].engine != nullptr) {
			DestroyRichEngine(volumes[index]);
		} else {
			ScriptedSensorOwner *owner = static_cast<ScriptedSensorOwner *>(volumes[index].owner);
			DestroyTouchSensor(volumes[index].sensor);
			delete owner;
		}
		volumes.erase(volumes.begin() + static_cast<std::ptrdiff_t>(index));
		return true;
	}
	return true;
}

void ScriptedWorldVolumesReset() {
	while (!volumes.empty()) {
		ScriptedVolumeDespawn(volumes.back().id, volumes.back().kind, nullptr);
	}
}

void ScriptedWorldEnginesReset() {
	for (std::size_t index = volumes.size(); index > 0; --index) {
		ScriptedVolumeRecord &record = volumes[index - 1];
		if (record.engine == nullptr && record.elevator == nullptr) {
			continue;
		}
		if (record.elevator != nullptr) {
			DestroyScriptedElevator(record);
		} else {
			DestroyRichEngine(record);
		}
		volumes.erase(volumes.begin() + static_cast<std::ptrdiff_t>(index - 1));
	}
}

bool ScriptedWorldSaveEngineState(std::string *data, std::string *error) {
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "engine state output is null";
		}
		return false;
	}
	std::uint32_t count = 0;
	for (const ScriptedVolumeRecord &record : volumes) {
		if (record.engine != nullptr || record.elevator != nullptr) {
			++count;
		}
	}
	data->clear();
	if (count == 0) {
		return true;
	}
	data->append("VSE1", 4);
	AppendEngineU32(data, 2);
	AppendEngineU32(data, count);
	for (const ScriptedVolumeRecord &record : volumes) {
		if (record.engine != nullptr) {
			const ScriptedEngine *engine = record.engine;
			AppendEngineU8(data, 0);
			AppendEngineU32(data, record.id);
			AppendEngineU8(data, static_cast<std::uint8_t>(engine->scripted_mode));
			AppendEngineU32(data, static_cast<std::uint32_t>(engine->Mode));
			AppendEngineU32(data, static_cast<std::uint32_t>(engine->Time));
			AppendEngineU32(data, static_cast<std::uint32_t>(engine->TouchFlag));
			AppendEngineU8(data, static_cast<std::uint8_t>(engine->LockFlag));
			AppendEngineU8(data, static_cast<std::uint8_t>(engine->ProcessFlag));
			AppendEngineU32(data, static_cast<std::uint32_t>(engine->ActiveTime));
			AppendEngineU32(data, static_cast<std::uint32_t>(engine->DeactiveTime));
		} else if (record.elevator != nullptr) {
			const ScriptedElevator *elevator = record.elevator;
			AppendEngineU8(data, 1);
			AppendEngineU32(data, record.id);
			AppendEngineU8(data, static_cast<std::uint8_t>(elevator->scripted_sensor_type));
			AppendEngineU32(data, static_cast<std::uint32_t>(elevator->UseFlag));
			AppendEngineU32(data, static_cast<std::uint32_t>(elevator->ActionFlag));
			AppendEngineU32(data, static_cast<std::uint32_t>(elevator->scripted_time));
			AppendEngineU8(
				data,
				static_cast<std::uint8_t>(
					elevator->ActionLink != nullptr ? elevator->ActionLink->Enable : 0
				)
			);
			AppendEngineU32(data, static_cast<std::uint32_t>(elevator->Mode));
			AppendEngineU32(data, static_cast<std::uint32_t>(elevator->ActiveTime));
			AppendEngineU32(data, static_cast<std::uint32_t>(elevator->DeactiveTime));
		}
	}
	return true;
}

bool ScriptedWorldLoadEngineState(std::string_view data, std::string *error) {
	if (data.empty()) {
		return true;
	}
	if (data.size() < 12 || data.substr(0, 4) != "VSE1") {
		if (error != nullptr) {
			*error = "engine state has an unknown magic";
		}
		return false;
	}
	std::size_t offset = 4;
	std::uint32_t version = 0;
	std::uint32_t count = 0;
	if (!ReadEngineU32(data, &offset, &version) || (version != 1 && version != 2) ||
		!ReadEngineU32(data, &offset, &count) || count > kMaxScriptedVolumes) {
		if (error != nullptr) {
			*error = "engine state header is invalid";
		}
		return false;
	}
	for (std::uint32_t index = 0; index < count; ++index) {
		std::uint8_t driver = 0;
		if (version >= 2 && !ReadEngineU8(data, &offset, &driver)) {
			if (error != nullptr) {
				*error = "engine state is truncated";
			}
			return false;
		}
		if (driver == 0) {
			std::uint32_t id = 0;
			std::uint8_t mode = 0;
			std::uint32_t engine_mode = 0;
			std::uint32_t time = 0;
			std::uint32_t touch_flag = 0;
			std::uint8_t lock_flag = 0;
			std::uint8_t process_flag = 0;
			std::uint32_t active_time = 0;
			std::uint32_t deactive_time = 0;
			if (!ReadEngineU32(data, &offset, &id) || !ReadEngineU8(data, &offset, &mode) ||
				!ReadEngineU32(data, &offset, &engine_mode) ||
				!ReadEngineU32(data, &offset, &time) ||
				!ReadEngineU32(data, &offset, &touch_flag) ||
				!ReadEngineU8(data, &offset, &lock_flag) ||
				!ReadEngineU8(data, &offset, &process_flag) ||
				!ReadEngineU32(data, &offset, &active_time) ||
				!ReadEngineU32(data, &offset, &deactive_time)) {
				if (error != nullptr) {
					*error = "engine state is truncated";
				}
				return false;
			}
			if (mode > kScriptedEngineModeCyclic || engine_mode > EngineModeList::OPEN ||
				lock_flag > 3 || time > 1000000 || active_time > 1000000 ||
				deactive_time > 1000000) {
				continue;
			}
			ScriptedVolumeRecord *record = FindVolume(id, ScriptedVolumeKind::Engine);
			if (record == nullptr || record->engine == nullptr) {
				continue;
			}
			ScriptedEngine *engine = record->engine;
			engine->scripted_mode = mode;
			engine->Mode = static_cast<int>(engine_mode);
			engine->Time = static_cast<int>(time);
			engine->TouchFlag = static_cast<int>(touch_flag);
			engine->LockFlag = lock_flag;
			engine->ProcessFlag = process_flag;
			engine->ActiveTime = static_cast<int>(active_time);
			engine->DeactiveTime = static_cast<int>(deactive_time);
			if (engine->MLLink != nullptr) {
				const bool active = engine->scripted_mode == kScriptedEngineModeCyclic
										? engine->Mode != EngineModeList::SEND_PROCESS
										: engine->Mode == EngineModeList::OPEN;
				engine->MLLink->setPhase(active ? engine->ActivePhase : engine->DeactivePhase, 0);
			}
			continue;
		}
		if (driver != 1) {
			if (error != nullptr) {
				*error = "engine state has an unknown driver";
			}
			return false;
		}
		std::uint32_t id = 0;
		std::uint8_t sensor_type = 0;
		std::uint32_t use_flag = 0;
		std::uint32_t action_flag = 0;
		std::uint32_t time = 0;
		std::uint8_t action_enable = 0;
		std::uint32_t mode = 0;
		std::uint32_t active_time = 0;
		std::uint32_t deactive_time = 0;
		if (!ReadEngineU32(data, &offset, &id) || !ReadEngineU8(data, &offset, &sensor_type) ||
			!ReadEngineU32(data, &offset, &use_flag) ||
			!ReadEngineU32(data, &offset, &action_flag) || !ReadEngineU32(data, &offset, &time) ||
			!ReadEngineU8(data, &offset, &action_enable) || !ReadEngineU32(data, &offset, &mode) ||
			!ReadEngineU32(data, &offset, &active_time) ||
			!ReadEngineU32(data, &offset, &deactive_time)) {
			if (error != nullptr) {
				*error = "elevator state is truncated";
			}
			return false;
		}
		if (sensor_type != SensorTypeList::ESCAVE && sensor_type != SensorTypeList::SPOT) {
			continue;
		}
		if (time > 1000000 || mode > EngineModeList::OPEN || active_time > 1000000 ||
			deactive_time > 1000000) {
			continue;
		}
		ScriptedVolumeRecord *record = FindVolume(id, ScriptedVolumeKind::Engine);
		if (record == nullptr || record->elevator == nullptr) {
			continue;
		}
		ScriptedElevator *elevator = record->elevator;
		elevator->scripted_sensor_type = sensor_type;
		elevator->UseFlag = use_flag != 0 ? 1 : 0;
		elevator->ActionFlag = action_flag != 0 ? 1 : 0;
		elevator->scripted_time = static_cast<int>(time);
		elevator->Mode = static_cast<int>(mode);
		elevator->ActiveTime = static_cast<int>(active_time);
		elevator->DeactiveTime = static_cast<int>(deactive_time);
		if (elevator->ActionLink != nullptr) {
			elevator->ActionLink->Enable = action_enable != 0 ? 1 : 0;
		}
		if (elevator->Owner != nullptr) {
			const bool present = CenterHasElevator(elevator->Owner, elevator);
			if (elevator->UseFlag != 0) {
				if (present) {
					elevator->Owner->LockedCenter(elevator);
				}
			} else if (!present && elevator->Owner->NumEnter < elevator->Owner->MaxEnter) {
				elevator->Owner->PutCenter(elevator);
			}
		}
		if (elevator->MLLink != nullptr) {
			elevator->MLLink->setPhase(
				elevator->UseFlag != 0 ? elevator->ActivePhase : elevator->DeactivePhase, 0
			);
		}
	}
	return true;
}

bool ScriptedBulletSpawn(const ScriptedBulletSpawnRequest &request, std::string *error) {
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
	if (vangers::legacy::action_dispatcher().Active != nullptr) {
		target = vangers::legacy::action_dispatcher().Active->R_curr;
	}
	if (getDistX(target.x, from.x) == 0 && getDistY(target.y, from.y) == 0) {
		target.x = XCYCL(from.x + 512);
	}
	bullet->CreateBullet(from, target, nullptr, &GameBulletData[template_index], nullptr, 512);
	bullet->ScriptedID = static_cast<int>(request.id);
	return true;
}

bool ScriptedBulletDespawn(std::uint32_t id, std::string *error) {
	(void)error;
	for (GeneralObject *object = BulletD.Tail; object != nullptr; object = object->NextTypeList) {
		BulletObject *bullet = static_cast<BulletObject *>(object);
		if (bullet->ScriptedID == static_cast<int>(id)) {
			bullet->Status |= SOBJ_DISCONNECT;
		}
	}
	return true;
}

void ScriptedWorldBulletsReset() {
	for (GeneralObject *object = BulletD.Tail; object != nullptr; object = object->NextTypeList) {
		BulletObject *bullet = static_cast<BulletObject *>(object);
		if (bullet->ScriptedID != 0) {
			bullet->Status |= SOBJ_DISCONNECT;
		}
	}
}

namespace {

struct ScriptedDevicePrototypeRecord {
	ScriptedDeviceTypeDefinition definition;
	int item_type = -1;
	StuffObject *prototype = nullptr;
};

std::vector<ScriptedDevicePrototypeRecord> device_prototypes;
ScriptedDeviceEventFn device_event_callback = nullptr;

int ScriptedDeviceTicks(int seconds) {
	if (seconds <= 0) {
		return 0;
	}
	const int ticks = static_cast<int>(std::round(seconds * 30.0 * vangers::legacy::game_time_coeff()));
	return ticks > 0 ? ticks : 1;
}

StuffObject *FindBaseDeviceTemplate(const std::string &name) {
	if (ItemD.NumDeviceType <= 0 || ItemD.DeviceTypeData == nullptr || vangers::legacy::item_table() == nullptr) {
		return nullptr;
	}
	for (int index = 0; index < ItemD.NumDeviceType; ++index) {
		StuffObject *candidate = ItemD.DeviceTypeData[index];
		if (candidate == nullptr || candidate->uvsDeviceType < 0 ||
			candidate->uvsDeviceType >= vangers::legacy::max_item_type()) {
			continue;
		}
		const uvsItemType *item = vangers::legacy::item_table()[candidate->uvsDeviceType];
		if (item != nullptr && item->name != nullptr && name == item->name) {
			return candidate;
		}
	}
	return nullptr;
}

int FindItemTypeByName(const std::string &name) {
	if (vangers::legacy::item_table() == nullptr) {
		return -1;
	}
	for (int index = 0; index < vangers::legacy::max_item_type(); ++index) {
		const uvsItemType *item = vangers::legacy::item_table()[index];
		if (item != nullptr && item->name != nullptr && name == item->name) {
			return index;
		}
	}
	return -1;
}

StuffObject *CreateDevicePrototype(StuffObject *base) {
	if (base == nullptr) {
		return nullptr;
	}
	StuffObject *prototype = nullptr;
	switch (base->StuffType) {
	case DEVICE_ID_GUN:
		prototype = new GunDevice;
		break;
	case DEVICE_ID_CHANGER:
		prototype = new ChangerDevice;
		break;
	default:
		prototype = new StuffObject;
		break;
	}
	prototype->GetDevice(base);
	return prototype;
}

void NotifyDeviceEvent(StuffObject *device, ScriptedDeviceEvent event) {
	if (device_event_callback == nullptr || device == nullptr) {
		return;
	}
	const int owner_id = device->Owner != nullptr ? device->Owner->ID : 0;
	const int slot = device->ActIntBuffer.slot;
	device_event_callback(
		static_cast<int>(event),
		device->ScriptedType.c_str(),
		static_cast<std::uint32_t>(device->ScriptedID),
		owner_id,
		slot,
		device->ScriptedAmmo,
		device->ScriptedCooldown
	);
}

void NotifyDeviceEmpty(StuffObject *device) {
	if (device->ScriptedEmpty != 0) {
		return;
	}
	device->ScriptedEmpty = 1;
	NotifyDeviceEvent(device, ScriptedDeviceEvent::Empty);
}

} // namespace

void ScriptedWorldSetDeviceEventCallback(ScriptedDeviceEventFn callback) {
	device_event_callback = callback;
}

bool ScriptedWorldDeviceCatalogReady() {
	return ItemD.NumDeviceType > 0 && ItemD.DeviceTypeData != nullptr && vangers::legacy::item_table() != nullptr;
}

bool ScriptedWorldRegisterDeviceTypes(
	const std::vector<ScriptedDeviceTypeDefinition> &definitions,
	std::vector<std::string> *warnings,
	std::string *error
) {
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (!ScriptedWorldDeviceCatalogReady()) {
		if (error != nullptr) {
			*error = "game device catalog is not loaded";
		}
		return false;
	}
	ScriptedWorldClearDeviceTypes();
	for (const ScriptedDeviceTypeDefinition &definition : definitions) {
		if (definition.type.empty() || definition.item_name.empty() ||
			definition.template_name.empty()) {
			if (warnings != nullptr) {
				warnings->push_back(definition.type + ": type, item and template are required");
			}
			continue;
		}
		StuffObject *base = FindBaseDeviceTemplate(definition.template_name);
		if (base == nullptr) {
			if (warnings != nullptr) {
				warnings->push_back(
					definition.type + ": unknown base device template " + definition.template_name
				);
			}
			continue;
		}
		const int item_type = FindItemTypeByName(definition.item_name);
		if (item_type < 0) {
			if (warnings != nullptr) {
				warnings->push_back(definition.type + ": unknown item " + definition.item_name);
			}
			continue;
		}
		if (definition.energy < 0 || definition.energy > 1000 || definition.cooldown < 0 ||
			definition.cooldown > 60 || definition.ammo < 0 || definition.ammo > 1000000) {
			if (warnings != nullptr) {
				warnings->push_back(definition.type + ": device rules are out of range");
			}
			continue;
		}
		StuffObject *prototype = CreateDevicePrototype(base);
		if (prototype == nullptr) {
			if (warnings != nullptr) {
				warnings->push_back(definition.type + ": cannot create device prototype");
			}
			continue;
		}
		prototype->uvsDeviceType = item_type;
		prototype->ScriptedType = definition.type;
		prototype->ScriptedEnergy = definition.energy;
		prototype->ScriptedCooldownMax = ScriptedDeviceTicks(definition.cooldown);
		prototype->ScriptedCooldown = 0;
		prototype->ScriptedAmmoMax = definition.ammo;
		prototype->ScriptedAmmo = definition.ammo;
		prototype->ScriptedEmpty = 0;
		if (vangers::legacy::item_table()[item_type] != nullptr) {
			prototype->ActIntBuffer.type = vangers::legacy::item_table()[item_type]->SteelerTypeEmpty;
		}

		ScriptedDevicePrototypeRecord record;
		record.definition = definition;
		record.item_type = item_type;
		record.prototype = prototype;
		device_prototypes.push_back(record);
	}
	return true;
}

void ScriptedWorldClearDeviceTypes() {
	for (ScriptedDevicePrototypeRecord &record : device_prototypes) {
		delete record.prototype;
	}
	device_prototypes.clear();
}

StuffObject *FindScriptedDevicePrototype(int item_type) {
	for (ScriptedDevicePrototypeRecord &record : device_prototypes) {
		if (record.item_type == item_type) {
			return record.prototype;
		}
	}
	return nullptr;
}

void ScriptedWorldDeviceEvent(StuffObject *device, ScriptedDeviceEvent event) {
	if (device == nullptr || device->ScriptedType.empty()) {
		return;
	}
	switch (event) {
	case ScriptedDeviceEvent::In:
		device->ScriptedCooldown = 0;
		device->ScriptedEmpty = 0;
		NotifyDeviceEvent(device, event);
		// The inventory item is now the save authority. Clear the world-store
		// id so a later drop cannot be removed by a physical reset.
		device->ScriptedID = 0;
		break;
	case ScriptedDeviceEvent::Out:
		device->ScriptedCooldown = 0;
		NotifyDeviceEvent(device, event);
		break;
	case ScriptedDeviceEvent::Active:
	case ScriptedDeviceEvent::Deactive:
		NotifyDeviceEvent(device, event);
		break;
	case ScriptedDeviceEvent::Empty:
		NotifyDeviceEmpty(device);
		break;
	case ScriptedDeviceEvent::Quant:
		if (device->ScriptedCooldown > 0) {
			--device->ScriptedCooldown;
			return;
		}
		if (device->ScriptedAmmoMax > 0 && device->ScriptedAmmo <= 0) {
			NotifyDeviceEmpty(device);
			return;
		}
		if (device->ScriptedEnergy > 0 && device->Owner != nullptr) {
			const int cost = device->ScriptedEnergy << 16;
			if (device->Owner->Energy < cost) {
				NotifyDeviceEmpty(device);
				return;
			}
			device->Owner->Energy -= cost;
		}
		if (device->ScriptedAmmoMax > 0) {
			--device->ScriptedAmmo;
		}
		if (device->ScriptedCooldownMax > 0) {
			device->ScriptedCooldown = device->ScriptedCooldownMax;
		}
		device->ScriptedEmpty = 0;
		NotifyDeviceEvent(device, event);
		break;
	}
}

bool ScriptedDeviceSpawn(const ScriptedDeviceSpawnRequest &request, std::string *error) {
	if (vangers::legacy::item_table() == nullptr || ItemD.NumDeviceType <= 0 || ItemD.DeviceTypeData == nullptr) {
		if (error != nullptr) {
			*error = "game device catalog is not loaded";
		}
		return false;
	}
	StuffObject *base =
		request.item_type >= 0 ? FindScriptedDevicePrototype(request.item_type) : nullptr;
	if (base == nullptr) {
		base = FindBaseDeviceTemplate(request.template_name);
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
	StuffObject *item = static_cast<StuffObject *>(ItemD.GetObject(storage));
	if (item == nullptr) {
		if (error != nullptr) {
			*error = "device pool is exhausted";
		}
		return false;
	}
	int model_id = -1;
	if (!request.model.empty() && !FindModel(request.model, &model_id, error)) {
		return false;
	}
	if (request.item_type >= 0 && request.item_type < vangers::legacy::max_item_type() &&
		vangers::legacy::item_table()[request.item_type] != nullptr) {
		item->ActIntBuffer.data0 = vangers::legacy::item_table()[request.item_type]->param1;
		item->ActIntBuffer.data1 = vangers::legacy::item_table()[request.item_type]->param2;
	}
	// CreateStuff copies the prototype model into the new object. Temporarily
	// override the prototype so the optional game.lst model is applied through
	// the normal model assignment instead of being patched after construction.
	const int prototype_model = base->ModelID;
	if (model_id >= 0) {
		base->ModelID = model_id;
	}
	item->CreateStuff(Vector(request.x, request.y, request.z), base, STUFF_CREATE_NONE);
	base->ModelID = prototype_model;
	if (model_id >= 0) {
		item->ModelID = model_id;
	}
	item->ScriptedID = static_cast<int>(request.id);
	return true;
}

bool ScriptedDeviceDespawn(std::uint32_t id, std::string *error) {
	(void)error;
	for (GeneralObject *object = ItemD.Tail; object != nullptr; object = object->NextTypeList) {
		StuffObject *item = static_cast<StuffObject *>(object);
		if (item->ScriptedID == static_cast<int>(id)) {
			item->Status |= SOBJ_DISCONNECT;
		}
	}
	return true;
}

void ScriptedWorldDevicesReset() {
	for (GeneralObject *object = ItemD.Tail; object != nullptr; object = object->NextTypeList) {
		StuffObject *item = static_cast<StuffObject *>(object);
		if (item->ScriptedID != 0) {
			item->Status |= SOBJ_DISCONNECT;
		}
	}
}

void ScriptedWorldObjectsReset() {
	ClearActive();
	pending.clear();
	current_world = vangers::legacy::current_world();
}

} // namespace vangers::uvs
