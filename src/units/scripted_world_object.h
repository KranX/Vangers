#ifndef VANGERS_UNITS_SCRIPTED_WORLD_OBJECT_H
#define VANGERS_UNITS_SCRIPTED_WORLD_OBJECT_H

#include <cstddef>
#include <cstdint>
#include <string>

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

using ScriptedWorldTouchFn = void (*)(
	int kind,
	std::uint32_t id,
	int object_id,
	int x,
	int y,
	int z
);
void ScriptedWorldSetTouchCallback(ScriptedWorldTouchFn callback);

struct ScriptedVolumeSpawnRequest {
	std::uint32_t id = 0;
	ScriptedVolumeKind kind = ScriptedVolumeKind::Sensor;
	int x = 0;
	int y = 0;
	int z = 0;
	int radius = 32;
	int height = 128;
};

bool ScriptedVolumeSpawn(
	const ScriptedVolumeSpawnRequest &request,
	std::string *error = nullptr
);
bool ScriptedVolumeDespawn(
	std::uint32_t id,
	ScriptedVolumeKind kind,
	std::string *error = nullptr
);
void ScriptedWorldVolumesReset();

// Physical projectile backed by a legacy BulletObject and a base bullet
// template. The headless bullet store remains the lifecycle authority.
struct ScriptedBulletSpawnRequest {
	std::uint32_t id = 0;
	int bullet_id = 0;
	int x = 0;
	int y = 0;
	int z = 0;
};

bool ScriptedBulletSpawn(
	const ScriptedBulletSpawnRequest &request,
	std::string *error = nullptr
);
bool ScriptedBulletDespawn(std::uint32_t id, std::string *error = nullptr);
void ScriptedWorldBulletsReset();

// Physical dropped device backed by a legacy StuffObject and a base device
// template. Attachment/use rules stay in the headless device store.
struct ScriptedDeviceSpawnRequest {
	std::uint32_t id = 0;
	std::string template_name;
	int x = 0;
	int y = 0;
	int z = 0;
};

bool ScriptedDeviceSpawn(
	const ScriptedDeviceSpawnRequest &request,
	std::string *error = nullptr
);
bool ScriptedDeviceDespawn(std::uint32_t id, std::string *error = nullptr);
void ScriptedWorldDevicesReset();

void ScriptedWorldObjectsReset();

} // namespace vangers::uvs

#endif // VANGERS_UNITS_SCRIPTED_WORLD_OBJECT_H
