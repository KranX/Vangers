#include "network_object_world.h"

#include "network.h"
#include "network_object_store.h"
#include "units/scripted_world_object.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace vangers::network {

namespace {

struct RenderedEntity {
	std::uint64_t revision = 0;
	int x = 0;
	int y = 0;
	int z = 0;
	int scale_percent = 100;
	std::string model;
	std::string label;
};

std::map<std::uint64_t, RenderedEntity> rendered;
int rendered_world = -1;

const NetworkObjectProperty *FindField(const NetworkObjectRecord &record, const char *name) {
	for (const NetworkObjectProperty &field : record.properties) {
		if (field.name == name) {
			return &field;
		}
	}
	return nullptr;
}

std::string FieldText(const NetworkObjectRecord &record, const char *name) {
	const NetworkObjectProperty *field = FindField(record, name);
	return field != nullptr && field->type == 3 ? field->text_value : std::string();
}

std::int64_t FieldInt(const NetworkObjectRecord &record, const char *name, std::int64_t fallback) {
	const NetworkObjectProperty *field = FindField(record, name);
	return field != nullptr && (field->type == 1 || field->type == 2) ? field->int_value : fallback;
}

RenderedEntity Describe(const NetworkObjectRecord &record) {
	RenderedEntity description;
	description.revision = record.revision;
	description.x = record.x;
	description.y = record.y;
	description.z = static_cast<int>(FieldInt(record, "z", 128));
	description.scale_percent = static_cast<int>(FieldInt(record, "scale_percent", 100));
	description.model = FieldText(record, "model");
	description.label = FieldText(record, "label");
	if (description.label.empty()) {
		description.label = std::to_string(record.id.index);
	}
	return description;
}

bool Same(const RenderedEntity &left, const RenderedEntity &right) {
	return left.revision == right.revision && left.x == right.x && left.y == right.y &&
		   left.z == right.z && left.scale_percent == right.scale_percent &&
		   left.model == right.model && left.label == right.label;
}

void Despawn(std::uint64_t id) {
	vangers::uvs::ScriptedWorldDespawn(static_cast<std::uint32_t>(id), nullptr);
}

void Clear() {
	for (const auto &[id, entity] : rendered) {
		(void)entity;
		Despawn(id);
	}
	rendered.clear();
	rendered_world = -1;
}

} // namespace

void NetworkObjectWorldQuant(int world, const NetworkObjectStore &objects) {
	if (rendered_world != world) {
		Clear();
		rendered_world = world;
	}

	const std::vector<NetworkObjectRecord> snapshot =
		objects.Snapshot(static_cast<std::uint16_t>(world));
	std::map<std::uint64_t, bool> seen;
	for (const NetworkObjectRecord &record : snapshot) {
		const std::uint64_t id = record.id.ToU64();
		seen[id] = true;
		const RenderedEntity description = Describe(record);
		const auto found = rendered.find(id);
		if (found != rendered.end() && Same(found->second, description)) {
			continue;
		}
		if (found != rendered.end()) {
			Despawn(id);
			rendered.erase(found);
		}
		if (description.model.empty()) {
			continue;
		}
		vangers::uvs::ScriptedWorldSpawnRequest request;
		request.id = static_cast<std::uint32_t>(id);
		request.model = description.model;
		request.x = description.x;
		request.y = description.y;
		request.z = description.z;
		request.scale_percent = description.scale_percent;
		request.label = description.label;
		std::string error;
		if (!vangers::uvs::ScriptedWorldSpawn(request, &error)) {
			network_log_printf(
				"OBJECT_WORLD",
				"result=spawn_failed id=%llu model=%s error=%s",
				static_cast<unsigned long long>(id),
				description.model.c_str(),
				error.c_str()
			);
			continue;
		}
		rendered[id] = description;
	}

	for (auto it = rendered.begin(); it != rendered.end();) {
		if (seen.find(it->first) != seen.end()) {
			++it;
			continue;
		}
		Despawn(it->first);
		it = rendered.erase(it);
	}

	NetworkGameModeQuant();
}

void NetworkObjectWorldReset() {
	Clear();
}

} // namespace vangers::network
