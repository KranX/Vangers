#ifndef VANGERS_UNITS_SCRIPTED_WORLD_OBJECT_H
#define VANGERS_UNITS_SCRIPTED_WORLD_OBJECT_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

struct StuffObject;

namespace vangers::uvs {

// One rendered scripted object. The legacy Object model supplies drawing,
// screen projection and the base list; the scripted store still owns ids,
// behavior and saved state.
struct ScriptedWorldSpawnRequest {
	std::uint32_t id = 0;
	std::string model;
	int x = 0;
	int y = 0;
	int z = 0;
	// Visual size in percent of the model's native game.lst scale.
	int scale_percent = 100;
	// Optional short screen-space label drawn next to the object. Digits and a
	// few symbols are rendered by the built-in pixel font.
	std::string label;
};

// Creates a rendered object for the current world. Returns false without
// touching the world when the game model catalog is unavailable or the model id
// is out of range. The request is remembered so the object reappears when the
// player returns to the world it was spawned in.
bool ScriptedWorldSpawn(const ScriptedWorldSpawnRequest &request, std::string *error = nullptr);
// Removes the rendered object and its remembered request. Unknown ids are
// accepted so a save load can clear stale physical state.
bool ScriptedWorldDespawn(std::uint32_t id, std::string *error = nullptr);
// Updates visibility/screen coordinates once per frame. When the world changes,
// active objects are detached and requests for the new world are recreated.
void ScriptedWorldQuant();
// Removes every rendered object and remembered request. Used on save load and
// when the legacy world is reopened.
void ScriptedWorldReset();
std::size_t ScriptedWorldCount();

// Physical sensor/engine touch volume. The legacy SensorDataType supplies the
// collision volume; touch is routed to the headless behavior store.
enum class ScriptedVolumeKind {
	Sensor = 0,
	Engine = 1,
};

using ScriptedWorldTouchFn =
	void (*)(int kind, std::uint32_t id, int object_id, int x, int y, int z);
void ScriptedWorldSetTouchCallback(ScriptedWorldTouchFn callback);

// Physical engine mode values used by ScriptedVolumeSpawnRequest.
constexpr int kScriptedEngineModeDoor = 0;
constexpr int kScriptedEngineModeCyclic = 1;
constexpr int kScriptedEngineModeElevator = 2;

struct ScriptedVolumeSpawnRequest {
	std::uint32_t id = 0;
	ScriptedVolumeKind kind = ScriptedVolumeKind::Sensor;
	int x = 0;
	int y = 0;
	int z = 0;
	int radius = 32;
	int height = 128;
	// Rich Engine driver. An empty model keeps the plain touch-volume driver;
	// a non-empty model is a mobile-location name loaded from data.vot and
	// animated between active_phase and deactive_phase.
	std::string model;
	int engine_mode = kScriptedEngineModeDoor;
	int open_time = 1;
	int close_time = 1;
	int active_phase = 0;
	int deactive_phase = 0;
	int sound_id = 0;
	int lock_flag = 0;
	// Existing uvs escave/spot name for kScriptedEngineModeElevator.
	std::string town;
};

bool ScriptedVolumeSpawn(const ScriptedVolumeSpawnRequest &request, std::string *error = nullptr);
bool ScriptedVolumeDespawn(std::uint32_t id, ScriptedVolumeKind kind, std::string *error = nullptr);
void ScriptedWorldVolumesReset();
// Removes only rich engine drivers and their mobile locations. Called before
// the legacy location/ML tables are released.
void ScriptedWorldEnginesReset();

// Physical engine state for the live save. The blob is empty when no rich
// engine exists. Load applies saved mode/timer/touch state to engines that were
// recreated from the scripted store; unknown ids are ignored.
bool ScriptedWorldSaveEngineState(std::string *data, std::string *error = nullptr);
bool ScriptedWorldLoadEngineState(std::string_view data, std::string *error = nullptr);

// Physical projectile backed by a legacy BulletObject and a base bullet
// template. The headless bullet store remains the lifecycle authority.
struct ScriptedBulletSpawnRequest {
	std::uint32_t id = 0;
	int bullet_id = 0;
	int x = 0;
	int y = 0;
	int z = 0;
};

bool ScriptedBulletSpawn(const ScriptedBulletSpawnRequest &request, std::string *error = nullptr);
bool ScriptedBulletDespawn(std::uint32_t id, std::string *error = nullptr);
void ScriptedWorldBulletsReset();

// Physical dropped device backed by a legacy StuffObject and a base device
// template. Attachment/use rules stay in the headless device store.
struct ScriptedDeviceSpawnRequest {
	std::uint32_t id = 0;
	std::string template_name;
	// Optional game.lst model override for the dropped world proxy. The base
	// device template still supplies the item class, size and rules.
	std::string model;
	// Optional scripted item identity and rules. `item_type` is the appended
	// uvsItemTable index; it preserves the device across inventory save/load.
	std::string type;
	std::string item_name;
	int item_type = -1;
	int energy = 0;
	int cooldown = 0;
	int ammo = 0;
	int x = 0;
	int y = 0;
	int z = 0;
};

bool ScriptedDeviceSpawn(const ScriptedDeviceSpawnRequest &request, std::string *error = nullptr);
bool ScriptedDeviceDespawn(std::uint32_t id, std::string *error = nullptr);
void ScriptedWorldDevicesReset();

// Device attachment/use hooks. The live bridge registers one callback that
// routes events to the scripted device behavior module.
enum class ScriptedDeviceEvent {
	In = 0,
	Out = 1,
	Active = 2,
	Deactive = 3,
	Quant = 4,
	Empty = 5,
};

using ScriptedDeviceEventFn = void (*)(
	int event,
	const char *type,
	std::uint32_t id,
	int owner_id,
	int slot,
	int ammo,
	int cooldown
);
void ScriptedWorldSetDeviceEventCallback(ScriptedDeviceEventFn callback);

// Data-only registration of scripted device item prototypes. Called after the
// legacy item/device tables are loaded. Invalid definitions are skipped and
// reported; the previous prototype set is replaced transactionally.
struct ScriptedDeviceTypeDefinition {
	std::string type;
	std::string item_name;
	std::string template_name;
	int energy = 0;
	int cooldown = 0;
	int ammo = 0;
};

bool ScriptedWorldRegisterDeviceTypes(
	const std::vector<ScriptedDeviceTypeDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);
void ScriptedWorldClearDeviceTypes();
// True after the legacy item table and base device templates are loaded.
bool ScriptedWorldDeviceCatalogReady();
// Prototype used by addDevice() to recreate a scripted device from its saved
// uvsItemTable index. Null when the item type is not a scripted device.
StuffObject *FindScriptedDevicePrototype(int item_type);

// Applies one device lifecycle event to a physical scripted device. Enforces
// cooldown/ammo/energy before calling the Lua device_quant hook.
void ScriptedWorldDeviceEvent(StuffObject *device, ScriptedDeviceEvent event);

void ScriptedWorldObjectsReset();

} // namespace vangers::uvs

#endif // VANGERS_UNITS_SCRIPTED_WORLD_OBJECT_H
