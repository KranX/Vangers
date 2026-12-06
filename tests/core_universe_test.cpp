#include "core/universe.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

} // namespace

int main() {
	namespace core = vangers::core;

	core::Universe universe;
	std::string error;
	Check(universe.AddWorld(core::UniverseWorld{"Alpha", 10, 10}, &error), "add Alpha", error);
	Check(universe.AddWorld(core::UniverseWorld{"Beta", 20, 20}, &error), "add Beta", error);
	Check(universe.AddWorld(core::UniverseWorld{"Gamma", 30, 30}, &error), "add Gamma", error);
	Check(universe.AddWorld(core::UniverseWorld{"Island", 40, 40}, &error), "add Island", error);

	Check(
		universe.AddPassage(core::UniversePassage{"Alpha", "Beta", 11, 12}, &error),
		"Alpha -> Beta",
		error
	);
	Check(
		universe.AddPassage(core::UniversePassage{"Beta", "Gamma", 21, 22}, &error),
		"Beta -> Gamma",
		error
	);
	Check(
		universe.AddPassage(core::UniversePassage{"Gamma", "Beta", 31, 32}, &error),
		"Gamma -> Beta",
		error
	);
	Check(
		universe.AddPassage(core::UniversePassage{"Beta", "Alpha", 41, 42}, &error),
		"Beta -> Alpha",
		error
	);
	Check(
		universe.AddTown(core::UniverseTown{"AlphaTown", "Alpha", core::TownKind::Escave}, &error),
		"AlphaTown",
		error
	);
	Check(
		universe.AddTown(core::UniverseTown{"GammaTown", "Gamma", core::TownKind::Spot}, &error),
		"GammaTown",
		error
	);

	core::ActorState actor;
	actor.id = 7;
	actor.name = "Runner";
	actor.world = "Alpha";
	actor.town = "AlphaTown";
	Check(universe.AddActor(actor, &error), "add actor", error);

	// Move is a one-step order and applies on the next advance.
	Check(universe.OrderMove(7, 100, 200, &error), "order move", error);
	Check(universe.Orders().size() == 1, "move order queued");
	Check(universe.AdvanceOrders(&error), "advance move", error);
	const core::ActorState *moved = universe.FindActor(7);
	Check(moved != nullptr && moved->x == 100 && moved->y == 200, "move applied");
	Check(universe.Orders().empty(), "move order completed");

	// Travel follows the directed passage route one world per advance.
	Check(universe.OrderTravel(7, "Gamma", &error), "order travel", error);
	Check(universe.Orders().size() == 1, "travel order queued");
	Check(universe.Orders()[0].route.size() == 2, "travel route has two legs");
	Check(universe.AdvanceOrders(&error), "advance travel first leg", error);
	const core::ActorState *first_leg = universe.FindActor(7);
	Check(
		first_leg != nullptr && first_leg->world == "Beta" && first_leg->town.empty() &&
			first_leg->x == 11 && first_leg->y == 12,
		"first travel leg"
	);
	Check(universe.Orders().size() == 1, "travel order still pending");
	Check(universe.AdvanceOrders(&error), "advance travel second leg", error);
	const core::ActorState *second_leg = universe.FindActor(7);
	Check(
		second_leg != nullptr && second_leg->world == "Gamma" && second_leg->x == 21 &&
			second_leg->y == 22,
		"second travel leg"
	);
	Check(universe.Orders().empty(), "travel order completed");

	// EnterTown routes to the target world and docks on the final step.
	Check(universe.OrderEnterTown(7, "AlphaTown", &error), "order enter town", error);
	Check(universe.Orders().size() == 1, "enter town queued");
	Check(universe.AdvanceOrders(&error), "advance enter town first leg", error);
	const core::ActorState *town_first = universe.FindActor(7);
	Check(
		town_first != nullptr && town_first->world == "Beta" && town_first->town.empty(),
		"enter town first leg"
	);
	Check(universe.AdvanceOrders(&error), "advance enter town second leg", error);
	const core::ActorState *town_second = universe.FindActor(7);
	Check(
		town_second != nullptr && town_second->world == "Alpha" &&
			town_second->town == "AlphaTown",
		"enter town final leg"
	);
	Check(universe.Orders().empty(), "enter town completed");

	// A target that is already current is a no-op and does not queue.
	const std::size_t order_count = universe.Orders().size();
	Check(universe.OrderTravel(7, "Alpha", &error), "travel to current world", error);
	Check(universe.Orders().size() == order_count, "current world is a no-op");
	Check(universe.OrderEnterTown(7, "AlphaTown", &error), "enter current town", error);
	Check(universe.Orders().size() == order_count, "current town is a no-op");

	// Missing route and missing actor are rejected.
	error.clear();
	Check(!universe.OrderTravel(7, "Island", &error), "travel to unreachable world");
	Check(error.find("route") != std::string::npos, "unreachable route error", error);
	error.clear();
	Check(!universe.OrderTravel(99, "Beta", &error), "travel with unknown actor");
	Check(error.find("actor") != std::string::npos, "unknown actor error", error);

	// State hash is stable for identical state and includes pending orders.
	const std::uint64_t before_hash = universe.StateHash();
	Check(before_hash == universe.StateHash(), "state hash is stable");
	Check(universe.OrderMove(7, 9, 9, &error), "queue hash order", error);
	Check(universe.StateHash() != before_hash, "pending order changes state hash");
	Check(universe.AdvanceOrders(&error), "advance hash order", error);
	Check(universe.StateHash() != before_hash, "actor change alters state hash");

	// Removing an actor drops its pending order instead of blocking the queue.
	Check(universe.OrderMove(7, 1, 2, &error), "queue removable order", error);
	Check(universe.RemoveActor(7), "remove actor");
	Check(universe.AdvanceOrders(&error), "advance after removal", error);
	Check(universe.Orders().empty(), "removed actor order dropped");

	// Same-world radius queries order by distance then id.
	std::map<std::uint32_t, core::ActorState> neighbor_actors;
	auto add_actor = [&neighbor_actors](std::uint32_t id, const char *world, int x, int y) {
		core::ActorState actor;
		actor.id = id;
		actor.world = world;
		actor.x = x;
		actor.y = y;
		neighbor_actors[id] = actor;
	};
	add_actor(1, "Alpha", 100, 100);
	add_actor(2, "Alpha", 103, 104);
	add_actor(3, "Alpha", 106, 108);
	add_actor(4, "Alpha", 100, 100);
	add_actor(5, "Beta", 100, 100);
	add_actor(6, "Alpha", 200, 200);

	const std::vector<core::ActorNeighbor> neighbors =
		core::FindNeighbors(neighbor_actors, 1, 10);
	Check(neighbors.size() == 3, "neighbor count");
	if (neighbors.size() == 3) {
		Check(neighbors[0].id == 4 && neighbors[0].distance == 0, "nearest same point");
		Check(neighbors[1].id == 2 && neighbors[1].distance == 5, "second neighbor");
		Check(neighbors[2].id == 3 && neighbors[2].distance == 10, "radius boundary");
	}
	Check(core::FindNeighbors(neighbor_actors, 999, 100).empty(), "unknown neighbor source");
	Check(core::FindNeighbors(neighbor_actors, 1, -1).empty(), "negative neighbor radius");

	return failures == 0 ? 0 : 1;
}
