#include "core/rng.h"
#include "core/universe.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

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

constexpr int kWorldCount = 10;
constexpr int kActorCount = 1000;
constexpr int kTicks = 180;

std::string WorldName(int index) {
	return "W" + std::to_string(index);
}

std::string TownName(int index) {
	return "T" + std::to_string(index);
}

struct Npc {
	std::uint32_t id = 0;
	std::uint32_t rng = 0;
	int busy = 0;
};

struct RunResult {
	std::vector<std::uint64_t> hashes;
	std::vector<double> tick_ms;
	std::uint64_t final_hash = 0;
	std::vector<std::string> worlds;
};

RunResult Run(int seed_offset) {
	using namespace vangers;
	namespace core = vangers::core;

	core::Universe universe;
	std::string error;
	for (int i = 0; i < kWorldCount; ++i) {
		Check(
			universe.AddWorld(core::UniverseWorld{WorldName(i), i + 1, i + 2}, &error),
			"add world",
			error
		);
	}
	for (int i = 0; i < kWorldCount; ++i) {
		core::UniverseTown town;
		town.name = TownName(i);
		town.world = WorldName(i);
		town.kind = core::TownKind::Spot;
		town.x = i * 100;
		town.y = -i * 100;
		Check(universe.AddTown(town, &error), "add town", error);
	}
	for (int i = 0; i < kWorldCount; ++i) {
		const int next = (i + 1) % kWorldCount;
		Check(
			universe.AddPassage(
				core::UniversePassage{WorldName(i), WorldName(next), i * 10, i * 20}, &error
			),
			"add passage",
			error
		);
		Check(
			universe.AddPassage(
				core::UniversePassage{WorldName(next), WorldName(i), next * 10, next * 20}, &error
			),
			"add reverse passage",
			error
		);
	}

	std::vector<Npc> npcs;
	npcs.reserve(kActorCount);
	for (int i = 0; i < kActorCount; ++i) {
		core::ActorState actor;
		actor.id = static_cast<std::uint32_t>(i + 1);
		actor.name = "NPC" + std::to_string(i + 1);
		actor.kind = "npc";
		actor.world = WorldName(i % kWorldCount);
		actor.town = TownName(i % kWorldCount);
		actor.x = i * 3;
		actor.y = -i * 5;
		actor.armor = 100;
		actor.energy = 100;
		Check(universe.AddActor(actor, &error), "add actor", error);

		Npc npc;
		npc.id = actor.id;
		npc.rng = core::RandomSeedForName(
			"npc:" + std::to_string(actor.id + static_cast<std::uint32_t>(seed_offset))
		);
		npc.busy = (i * 7) % 13;
		npcs.push_back(npc);
	}

	RunResult result;
	result.hashes.reserve(kTicks);
	result.tick_ms.reserve(kTicks);

	for (int tick = 0; tick < kTicks; ++tick) {
		const auto started = std::chrono::steady_clock::now();

		for (Npc &npc : npcs) {
			if (npc.busy > 0) {
				--npc.busy;
				continue;
			}

			const std::uint32_t action = core::NextRandom(npc.rng);
			const std::uint32_t value = core::NextRandom(npc.rng);
			const int choice = static_cast<int>(action % 3);
			bool queued = false;
			if (choice == 0) {
				queued = universe.OrderMove(
					npc.id,
					static_cast<int>(value % 100000),
					-static_cast<int>((value >> 8) % 100000),
					&error
				);
				npc.busy = 1;
			} else if (choice == 1) {
				queued = universe.OrderEnterTown(
					npc.id, TownName(static_cast<int>(value % kWorldCount)), &error
				);
				npc.busy = 32;
			} else {
				queued = universe.OrderTravel(
					npc.id, WorldName(static_cast<int>(value % kWorldCount)), &error
				);
				npc.busy = 32;
			}
			if (!queued) {
				Check(false, "queue AI order", error);
				return result;
			}
		}

		if (!universe.AdvanceOrders(&error)) {
			Check(false, "advance orders", error);
			return result;
		}

		const auto finished = std::chrono::steady_clock::now();
		result.tick_ms.push_back(
			std::chrono::duration<double, std::milli>(finished - started).count()
		);
		result.hashes.push_back(universe.StateHash());
	}

	result.final_hash = universe.StateHash();
	for (int i = 0; i < kActorCount; ++i) {
		const core::ActorState *actor = universe.FindActor(static_cast<std::uint32_t>(i + 1));
		result.worlds.push_back(actor != nullptr ? actor->world : std::string());
	}
	return result;
}

double Percentile(std::vector<double> values, double fraction) {
	if (values.empty()) {
		return 0.0;
	}
	std::sort(values.begin(), values.end());
	const std::size_t index =
		static_cast<std::size_t>(std::ceil(fraction * static_cast<double>(values.size())) - 1.0);
	return values[std::min(index, values.size() - 1)];
}

} // namespace

int main() {
	using namespace vangers;
	namespace core = vangers::core;

	const auto first = Run(0);
	const auto second = Run(0);
	Check(
		!first.hashes.empty() && first.hashes.size() == static_cast<std::size_t>(kTicks),
		"first run ticks"
	);
	Check(first.hashes == second.hashes, "1000-NPC replay hashes are identical");
	Check(first.final_hash == second.final_hash, "1000-NPC final state hash is identical");
	Check(first.worlds == second.worlds, "1000-NPC final worlds are identical");
	Check(
		!first.hashes.empty() && first.hashes.front() != first.hashes.back(),
		"1000-NPC simulation changed state"
	);

	int moved = 0;
	for (std::size_t i = 0; i < first.worlds.size(); ++i) {
		const int expected = static_cast<int>(i % kWorldCount);
		if (first.worlds[i] != WorldName(expected)) {
			++moved;
		}
	}
	Check(moved > 0, "AI moved at least one NPC through passages");

	// A different per-NPC seed must produce a different order stream. This is a
	// differential check that the harness actually feeds the shared RNG.
	const auto shifted = Run(1);
	Check(shifted.final_hash != first.final_hash, "seed changes the AI replay");

	double total_ms = 0.0;
	for (double tick_ms : first.tick_ms) {
		total_ms += tick_ms;
	}
	const double p50 = Percentile(first.tick_ms, 0.50);
	const double p99 = Percentile(first.tick_ms, 0.99);
	const double max_ms = Percentile(first.tick_ms, 1.0);

	std::cout << std::fixed << std::setprecision(3) << kActorCount << " NPCs x " << kTicks
			  << " ticks: p50=" << p50 << "ms p99=" << p99 << "ms max=" << max_ms
			  << "ms total=" << total_ms << "ms\n";

	// Generous budgets: catch algorithmic regressions (for example removing a
	// route cache or turning per-actor updates quadratic) without making the
	// test sensitive to shared-runner noise.
	Check(p99 < 3.0, "GATE-04 logical tick p99", std::to_string(p99) + "ms");
	Check(total_ms < 5000.0, "AI total budget", std::to_string(total_ms) + "ms");

	return failures == 0 ? 0 : 1;
}
