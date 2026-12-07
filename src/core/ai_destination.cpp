#include "ai_destination.h"

namespace vangers::core {

AiDestination ChooseAiDestination(
	const AiDestinationActor &actor,
	const std::vector<std::string> &worlds,
	const std::vector<std::string> &towns,
	const std::function<int(int)> &rnd
) {
	AiDestination result;
	const int roll = rnd(100);

	std::vector<std::string> town_targets;
	for (const std::string &town : towns) {
		if (town != actor.town) {
			town_targets.push_back(town);
		}
	}
	if (roll < 60 && !town_targets.empty()) {
		result.kind = AiDestination::Kind::EnterTown;
		result.target = town_targets[static_cast<std::size_t>(rnd(
			static_cast<int>(town_targets.size())
		))];
		return result;
	}

	std::vector<std::string> world_targets;
	for (const std::string &world : worlds) {
		if (world != actor.world) {
			world_targets.push_back(world);
		}
	}
	if (!world_targets.empty()) {
		result.kind = AiDestination::Kind::Travel;
		result.target = world_targets[static_cast<std::size_t>(rnd(
			static_cast<int>(world_targets.size())
		))];
		return result;
	}
	return result;
}

} // namespace vangers::core
