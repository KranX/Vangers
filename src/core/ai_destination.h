#ifndef VANGERS_CORE_AI_DESTINATION_H
#define VANGERS_CORE_AI_DESTINATION_H

#include <functional>
#include <string>
#include <vector>

namespace vangers::core {

// Pure destination policy for sleeping NPCs. The callback is called in the
// same order as scripts/ai/universe.lua: first RND(100), then the town pick,
// then the world pick.
struct AiDestinationActor {
	std::string world;
	std::string town;
};

struct AiDestination {
	enum class Kind {
		Idle,
		EnterTown,
		Travel,
	};

	Kind kind = Kind::Idle;
	std::string target;
};

AiDestination ChooseAiDestination(
	const AiDestinationActor &actor,
	const std::vector<std::string> &worlds,
	const std::vector<std::string> &towns,
	const std::function<int(int)> &rnd
);

} // namespace vangers::core

#endif // VANGERS_CORE_AI_DESTINATION_H
