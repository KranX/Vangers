#include "universe.h"

#include <cstddef>
#include <utility>

namespace vangers::core {
namespace {

bool Fail(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

} // namespace

void Universe::Clear() {
	worlds_.clear();
	towns_.clear();
	passages_.clear();
	world_names_.clear();
	town_names_.clear();
	shops_.clear();
	actors_.clear();
	actor_order_.clear();
}

bool Universe::AddWorld(UniverseWorld world, std::string *error) {
	if (world.name.empty()) {
		return Fail(error, "world name is empty");
	}
	if (world_names_.find(world.name) != world_names_.end()) {
		return Fail(error, "duplicate world: " + world.name);
	}
	worlds_.push_back(std::move(world));
	world_names_[worlds_.back().name] = worlds_.size() - 1;
	return true;
}

bool Universe::AddTown(UniverseTown town, std::string *error) {
	if (town.name.empty()) {
		return Fail(error, "town name is empty");
	}
	if (FindWorld(town.world) == nullptr) {
		return Fail(error, "unknown world for town " + town.name + ": " + town.world);
	}
	if (town_names_.find(town.name) != town_names_.end()) {
		return Fail(error, "duplicate town: " + town.name);
	}
	towns_.push_back(std::move(town));
	town_names_[towns_.back().name] = towns_.size() - 1;
	shops_.emplace(towns_.back().name, Shop(towns_.back().name));
	return true;
}

bool Universe::AddPassage(UniversePassage passage, std::string *error) {
	if (FindWorld(passage.from_world) == nullptr || FindWorld(passage.to_world) == nullptr) {
		return Fail(
			error,
			"passage references an unknown world: " + passage.from_world + " -> " + passage.to_world
		);
	}
	passages_.push_back(std::move(passage));
	return true;
}

bool Universe::AddActor(ActorState actor, std::string *error) {
	if (actors_.find(actor.id) != actors_.end()) {
		return Fail(error, "duplicate actor id");
	}
	if (!actor.world.empty() && FindWorld(actor.world) == nullptr) {
		return Fail(error, "unknown actor world: " + actor.world);
	}
	if (!actor.town.empty()) {
		const UniverseTown *town = FindTown(actor.town);
		if (town == nullptr) {
			return Fail(error, "unknown actor town: " + actor.town);
		}
		if (!actor.world.empty() && town->world != actor.world) {
			return Fail(error, "actor town is in another world");
		}
		if (actor.world.empty()) {
			actor.world = town->world;
		}
	}
	actor_order_.push_back(actor.id);
	actors_.emplace(actor.id, std::move(actor));
	return true;
}

bool Universe::RemoveActor(std::uint32_t id) {
	const auto found = actors_.find(id);
	if (found == actors_.end()) {
		return false;
	}
	actors_.erase(found);
	for (std::size_t i = 0; i < actor_order_.size(); ++i) {
		if (actor_order_[i] == id) {
			actor_order_.erase(actor_order_.begin() + static_cast<std::ptrdiff_t>(i));
			break;
		}
	}
	return true;
}

const UniverseWorld *Universe::FindWorld(std::string_view name) const {
	const auto found = world_names_.find(std::string(name));
	return found == world_names_.end() ? nullptr : &worlds_[found->second];
}

const UniverseTown *Universe::FindTown(std::string_view name) const {
	const auto found = town_names_.find(std::string(name));
	return found == town_names_.end() ? nullptr : &towns_[found->second];
}

const UniversePassage *Universe::FindPassage(std::string_view from, std::string_view to) const {
	for (const UniversePassage &passage : passages_) {
		if (passage.from_world == from && passage.to_world == to) {
			return &passage;
		}
	}
	return nullptr;
}

const Shop *Universe::FindShop(std::string_view town) const {
	const auto found = shops_.find(std::string(town));
	return found == shops_.end() ? nullptr : &found->second;
}

Shop *Universe::FindShop(std::string_view town) {
	const auto found = shops_.find(std::string(town));
	return found == shops_.end() ? nullptr : &found->second;
}

const ActorState *Universe::FindActor(std::uint32_t id) const {
	const auto found = actors_.find(id);
	return found == actors_.end() ? nullptr : &found->second;
}

ActorState *Universe::FindActor(std::uint32_t id) {
	const auto found = actors_.find(id);
	return found == actors_.end() ? nullptr : &found->second;
}

bool Universe::EnterTown(std::uint32_t actor_id, std::string_view town, std::string *error) {
	ActorState *actor = FindActor(actor_id);
	if (actor == nullptr) {
		return Fail(error, "unknown actor");
	}
	const UniverseTown *target = FindTown(town);
	if (target == nullptr) {
		return Fail(error, "unknown town: " + std::string(town));
	}
	if (!actor->world.empty() && actor->world != target->world) {
		return Fail(error, "town is in another world");
	}
	actor->world = target->world;
	actor->town = target->name;
	return true;
}

bool Universe::Travel(std::uint32_t actor_id, std::string_view target_world, std::string *error) {
	ActorState *actor = FindActor(actor_id);
	if (actor == nullptr) {
		return Fail(error, "unknown actor");
	}
	const UniverseWorld *target = FindWorld(target_world);
	if (target == nullptr) {
		return Fail(error, "unknown world: " + std::string(target_world));
	}
	if (actor->world == target->name) {
		return true;
	}

	const UniversePassage *passage = FindPassage(actor->world, target->name);
	if (passage == nullptr) {
		return Fail(error, "no passage to world: " + target->name);
	}

	actor->world = target->name;
	actor->town.clear();
	actor->x = passage->x;
	actor->y = passage->y;
	return true;
}

} // namespace vangers::core
