#include "universe.h"

#include "state_hash.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <queue>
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

std::vector<ActorNeighbor> FindNeighbors(
	const std::map<std::uint32_t, ActorState> &actors,
	std::uint32_t source_id,
	int radius
) {
	std::vector<ActorNeighbor> result;
	const auto source = actors.find(source_id);
	if (source == actors.end() || radius < 0) {
		return result;
	}

	const long long radius_squared = static_cast<long long>(radius) * radius;
	for (const auto &entry : actors) {
		if (entry.first == source_id || entry.second.world != source->second.world) {
			continue;
		}
		const long long dx = static_cast<long long>(entry.second.x) - source->second.x;
		const long long dy = static_cast<long long>(entry.second.y) - source->second.y;
		const long long distance_squared = dx * dx + dy * dy;
		if (distance_squared > radius_squared) {
			continue;
		}
		result.push_back(
			ActorNeighbor{
				entry.first,
				static_cast<int>(std::sqrt(static_cast<double>(distance_squared))),
			}
		);
	}

	std::sort(
		result.begin(),
		result.end(),
		[](const ActorNeighbor &left, const ActorNeighbor &right) {
			if (left.distance != right.distance) {
				return left.distance < right.distance;
			}
			return left.id < right.id;
		}
	);
	return result;
}

bool KillerEligible(bool bunch_kill_flag, int killer_count, bool sleeping) {
	return bunch_kill_flag && killer_count < 2 && sleeping;
}

CaravanCargo ChooseCaravanCargo(
	bool caravan_mech,
	bool bunch_unable,
	bool has_artifact,
	bool has_part
) {
	if (!caravan_mech || bunch_unable) {
		return CaravanCargo::None;
	}
	if (has_artifact) {
		return CaravanCargo::Artifact;
	}
	if (has_part) {
		return CaravanCargo::MechosPart;
	}
	return CaravanCargo::None;
}

DollyStep AdvanceDolly(
	int x,
	int y,
	int x_speed,
	int y_speed,
	int world_width,
	int world_height,
	int tail_index,
	int tail_counter
) {
	DollyStep step;
	step.x = x;
	step.y = y;
	if (world_width > 0 && world_height > 0) {
		step.x = (x + x_speed) & (world_width - 1);
		step.y = (y + y_speed) & (world_height - 1);
	}
	step.tail_slot = tail_index;
	step.tail_index = tail_index;
	step.tail_counter = tail_counter;
	if (tail_counter == 0) {
		step.tail_marked = true;
		step.tail_index = (tail_index + 1) % kDollyTailLen;
		step.tail_counter = 1;
	} else {
		++step.tail_counter;
		if (step.tail_counter == kDollyTailPeriod) {
			step.tail_counter = 0;
		}
	}
	return step;
}

DollyQuantMode DecideDollyQuant(int status) {
	if (status == 0) {
		return DollyQuantMode::Move;
	}
	if (status == 1 || status == 2) {
		return DollyQuantMode::Idle;
	}
	return DollyQuantMode::Abort;
}

DollyTargetMode DecideDollyTarget(bool target_found, int distance, int target_radius) {
	if (!target_found || distance >= 80) {
		return DollyTargetMode::Wander;
	}
	if (distance < target_radius * 2) {
		return DollyTargetMode::Catch;
	}
	return DollyTargetMode::Approach;
}

int DollyCirtStrength(
	const int *tail_x,
	const int *tail_y,
	int count,
	int x,
	int y,
	int dolly_index
) {
	int range = kDollyCirtRange;
	if (tail_x != nullptr && tail_y != nullptr) {
		for (int i = 0; i < count; ++i) {
			const long long dx = static_cast<long long>(tail_x[i]) - x;
			const long long dy = static_cast<long long>(tail_y[i]) - y;
			const int length =
				static_cast<int>(std::sqrt(static_cast<double>(dx * dx + dy * dy)));
			if (length < range) {
				range = length;
			}
		}
	}

	int band = 0;
	if (range < kDollyCirtRadius) {
		if (range >= kDollyCirtRadius / 2) {
			band = 1;
		} else if (range >= kDollyCirtRadius / 4) {
			band = 2;
		} else if (range >= kDollyCirtRadius / 6) {
			band = 3;
		} else if (range >= kDollyCirtRadius / 8) {
			band = 4;
		} else if (range >= kDollyCirtRadius / 16) {
			band = 5;
		} else if (range >= kDollyCirtRadius / 40) {
			band = 6;
		} else {
			band = 7;
		}
	}
	return band << (dolly_index * 3);
}

CirtContainerScore ScoreCirtContainer(
	int param1,
	int param2,
	const int *stage_dolly_indices,
	int stage_count,
	int current_dolly_index,
	int dolly_index_count,
	bool abort_on_good
) {
	CirtContainerScore score;
	if (param2 == 0) {
		return score;
	}

	int best_good = 0;
	int best_bad = 0;
	int cool_index = 0;
	int remaining = param2;

	if (stage_dolly_indices != nullptr) {
		for (int i = 0; i < stage_count; ++i) {
			const int index = stage_dolly_indices[i];
			if ((1 << index) & remaining) {
				const int nibble = (param1 >> (index * 3)) & 7;
				if (best_good < nibble) {
					best_good = nibble;
					cool_index = index;
				}
				remaining ^= (1 << index);
			}
		}
	}

	if (remaining) {
		for (int i = 1; i < dolly_index_count; ++i) {
			if ((1 << i) & remaining) {
				const int nibble = (param1 >> (i * 3)) & 7;
				if (best_bad < nibble) {
					best_bad = nibble;
				}
			}
		}
	}

	if (abort_on_good && best_good >= best_bad && best_good > 0) {
		return score;
	}

	if (best_good >= best_bad && best_good > 0) {
		score.cool_index = cool_index;
		score.strength = (param1 >> (cool_index * 3)) & 7;
		score.good =
			cool_index == current_dolly_index ? 2 * score.strength : score.strength;
		score.accepted = true;
		return score;
	}

	score.bad = best_bad;
	return score;
}

FlyFarmerStep AdvanceFlyFarmer(
	int x,
	int y,
	int x_speed,
	int y_speed,
	int world_width,
	int world_height,
	int timer,
	bool corn
) {
	FlyFarmerStep step;
	step.x = x;
	step.y = y;
	if (world_width > 0 && world_height > 0) {
		step.x = (x + x_speed) & (world_width - 1);
		step.y = (y + y_speed) & (world_height - 1);
	}
	step.timer = timer + 1;
	step.corn_check = step.timer > kFlyFarmerFirstTime && corn;
	step.remove_check = step.timer <= kFlyFarmerLive;
	return step;
}

FlyFarmerQuantDecision DecideFlyFarmerQuant(
	const FlyFarmerStep &step,
	bool grow_roll_zero,
	bool remove_roll_zero,
	bool speed_roll_zero
) {
	FlyFarmerQuantDecision decision;
	decision.grow_corn = step.corn_check && grow_roll_zero;
	decision.remove_target = !step.remove_check || (step.remove_check && remove_roll_zero);
	decision.change_speed = speed_roll_zero;
	return decision;
}

bool MechUsableForQuest(int mech_type, int counter, int main_half) {
	return mech_type <= main_half + counter;
}

int CornStackAmount(int current, int roll) {
	int amount = current + roll + 1;
	if (amount > 10) {
		amount = 10;
	}
	return amount;
}

bool FlyFarmerCanReceiveCorn(
	bool is_vanger,
	bool same_world,
	bool is_player,
	bool is_player_slave,
	bool is_moving,
	bool is_bunch_slave,
	bool bunch_color_is_beebo,
	bool nearby
) {
	if (!is_vanger || !same_world || is_player || is_player_slave || !is_moving) {
		return false;
	}
	if (is_bunch_slave && !bunch_color_is_beebo) {
		return false;
	}
	return nearby;
}

int WorldRouteHop(unsigned int linkage, int hop_index) {
	if (hop_index < 0 || hop_index >= 8) {
		return 0;
	}
	return static_cast<int>((linkage >> (4 * hop_index)) & 0x0000000F);
}

int PlanWorldRoute(
	unsigned int linkage,
	int from_world,
	int to_world,
	int world_count,
	int first_hop,
	int *route,
	int route_capacity
) {
	if (from_world == to_world || route == nullptr || route_capacity <= 0) {
		return 0;
	}
	const int start = first_hop < 0 ? 0 : first_hop;
	int count = 0;
	for (int hop_index = start; hop_index < 8 && count < route_capacity; ++hop_index) {
		const int hop = WorldRouteHop(linkage, hop_index);
		const int next = hop < 0 || hop >= world_count ? to_world : hop;
		route[count++] = next;
		if (next == to_world) {
			break;
		}
	}
	return count;
}

CirtChaseOutcome DecideCirtChase(
	bool harvest_mech,
	int dolly_world,
	bool dolly_caught,
	int killer_count,
	bool roll_zero
) {
	if (!harvest_mech || dolly_world > 3) {
		return CirtChaseOutcome::Blocked;
	}
	if (!dolly_caught) {
		return CirtChaseOutcome::Chase;
	}
	if (roll_zero && killer_count < 2) {
		return CirtChaseOutcome::Capture;
	}
	return CirtChaseOutcome::Retreat;
}

void Universe::Clear() {
	worlds_.clear();
	towns_.clear();
	passages_.clear();
	world_names_.clear();
	town_names_.clear();
	shops_.clear();
	actors_.clear();
	actor_order_.clear();
	orders_.clear();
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

bool Universe::FindRoute(
	std::string_view from,
	std::string_view to,
	std::vector<std::string> *route
) const {
	route->clear();
	if (from == to) {
		return true;
	}
	if (FindWorld(from) == nullptr || FindWorld(to) == nullptr) {
		return false;
	}

	std::map<std::string, std::string> parent;
	std::queue<std::string> pending;
	parent.emplace(std::string(from), std::string());
	pending.push(std::string(from));

	while (!pending.empty()) {
		const std::string current = std::move(pending.front());
		pending.pop();
		if (current == to) {
			break;
		}
		for (const UniversePassage &passage : passages_) {
			if (passage.from_world != current) {
				continue;
			}
			if (parent.find(passage.to_world) != parent.end()) {
				continue;
			}
			parent.emplace(passage.to_world, current);
			pending.push(passage.to_world);
		}
	}

	if (parent.find(std::string(to)) == parent.end()) {
		return false;
	}

	std::string step = std::string(to);
	while (step != from) {
		route->push_back(step);
		step = parent[step];
	}
	std::reverse(route->begin(), route->end());
	return true;
}

bool Universe::OrderMove(std::uint32_t actor_id, int x, int y, std::string *error) {
	ActorState *actor = FindActor(actor_id);
	if (actor == nullptr) {
		return Fail(error, "unknown actor");
	}

	UniverseOrder order;
	order.type = UniverseOrderType::Move;
	order.actor_id = actor_id;
	order.x = x;
	order.y = y;
	orders_.push_back(std::move(order));
	return true;
}

bool Universe::OrderEnterTown(
	std::uint32_t actor_id,
	std::string_view town,
	std::string *error
) {
	ActorState *actor = FindActor(actor_id);
	if (actor == nullptr) {
		return Fail(error, "unknown actor");
	}
	const UniverseTown *target = FindTown(town);
	if (target == nullptr) {
		return Fail(error, "unknown town: " + std::string(town));
	}
	if (actor->world.empty()) {
		return Fail(error, "actor has no world");
	}
	if (actor->town == target->name) {
		return true;
	}

	std::vector<std::string> route;
	if (!FindRoute(actor->world, target->world, &route)) {
		return Fail(error, "no passage route to town: " + std::string(town));
	}

	UniverseOrder order;
	order.type = UniverseOrderType::EnterTown;
	order.actor_id = actor_id;
	order.target = target->name;
	order.route = std::move(route);
	orders_.push_back(std::move(order));
	return true;
}

bool Universe::OrderTravel(
	std::uint32_t actor_id,
	std::string_view target_world,
	std::string *error
) {
	ActorState *actor = FindActor(actor_id);
	if (actor == nullptr) {
		return Fail(error, "unknown actor");
	}
	const UniverseWorld *target = FindWorld(target_world);
	if (target == nullptr) {
		return Fail(error, "unknown world: " + std::string(target_world));
	}
	if (actor->world.empty()) {
		return Fail(error, "actor has no world");
	}
	if (actor->world == target->name) {
		return true;
	}

	std::vector<std::string> route;
	if (!FindRoute(actor->world, target->name, &route)) {
		return Fail(error, "no passage route to world: " + target->name);
	}

	UniverseOrder order;
	order.type = UniverseOrderType::Travel;
	order.actor_id = actor_id;
	order.target = target->name;
	order.route = std::move(route);
	orders_.push_back(std::move(order));
	return true;
}

bool Universe::AdvanceOrders(std::string *error) {
	for (auto it = orders_.begin(); it != orders_.end();) {
		UniverseOrder &order = *it;
		ActorState *actor = FindActor(order.actor_id);
		if (actor == nullptr) {
			it = orders_.erase(it);
			continue;
		}

		if (order.type == UniverseOrderType::Move) {
			actor->x = order.x;
			actor->y = order.y;
			it = orders_.erase(it);
			continue;
		}

		if (order.type == UniverseOrderType::EnterTown) {
			const UniverseTown *town = FindTown(order.target);
			if (town == nullptr) {
				return Fail(error, "order references an unknown town: " + order.target);
			}
			if (order.route.empty()) {
				if (actor->world != town->world) {
					return Fail(error, "order town is in another world: " + order.target);
				}
				actor->town = town->name;
				it = orders_.erase(it);
				continue;
			}
		}

		if (order.route.empty()) {
			return Fail(error, "order has no route to: " + order.target);
		}

		const std::string next_world = order.route.front();
		const UniversePassage *passage = FindPassage(actor->world, next_world);
		if (passage == nullptr) {
			return Fail(
				error,
				"order has no passage from " + actor->world + " to " + next_world
			);
		}
		actor->world = next_world;
		actor->town.clear();
		actor->x = passage->x;
		actor->y = passage->y;
		order.route.erase(order.route.begin());

		if (order.route.empty()) {
			if (order.type == UniverseOrderType::EnterTown) {
				const UniverseTown *town = FindTown(order.target);
				if (town == nullptr) {
					return Fail(error, "order references an unknown town: " + order.target);
				}
				if (actor->world != town->world) {
					return Fail(error, "order town is in another world: " + order.target);
				}
				actor->town = town->name;
			}
			it = orders_.erase(it);
		} else {
			++it;
		}
	}
	return true;
}

std::uint64_t Universe::StateHash() const noexcept {
	StateHasher hash;
	hash.AddUInt32(static_cast<std::uint32_t>(worlds_.size()));
	for (const UniverseWorld &world : worlds_) {
		hash.AddString(world.name);
		hash.AddInt(world.x_power);
		hash.AddInt(world.y_power);
	}

	hash.AddUInt32(static_cast<std::uint32_t>(towns_.size()));
	for (const UniverseTown &town : towns_) {
		hash.AddString(town.name);
		hash.AddString(town.world);
		hash.AddInt(static_cast<int>(town.kind));
		hash.AddInt(town.x);
		hash.AddInt(town.y);
	}

	hash.AddUInt32(static_cast<std::uint32_t>(passages_.size()));
	for (const UniversePassage &passage : passages_) {
		hash.AddString(passage.from_world);
		hash.AddString(passage.to_world);
		hash.AddInt(passage.x);
		hash.AddInt(passage.y);
	}

	hash.AddUInt32(static_cast<std::uint32_t>(shops_.size()));
	for (const auto &entry : shops_) {
		HashShop(hash, entry.second);
	}

	hash.AddUInt32(static_cast<std::uint32_t>(actor_order_.size()));
	for (std::uint32_t id : actor_order_) {
		const auto found = actors_.find(id);
		if (found != actors_.end()) {
			HashActor(hash, found->second);
		}
	}

	hash.AddUInt32(static_cast<std::uint32_t>(orders_.size()));
	for (const UniverseOrder &order : orders_) {
		hash.AddInt(static_cast<int>(order.type));
		hash.AddUInt32(order.actor_id);
		hash.AddInt(order.x);
		hash.AddInt(order.y);
		hash.AddString(order.target);
		hash.AddUInt32(static_cast<std::uint32_t>(order.route.size()));
		for (const std::string &step : order.route) {
			hash.AddString(step);
		}
	}
	return hash.Value();
}

} // namespace vangers::core
