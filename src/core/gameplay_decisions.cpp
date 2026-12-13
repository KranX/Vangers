#include "gameplay_decisions.h"

namespace vangers::core {
namespace {

const GameplayDecisions *g_decisions = nullptr;

} // namespace

void SetGameplayDecisions(const GameplayDecisions *decisions) {
	g_decisions = decisions;
}

const GameplayDecisions *CurrentGameplayDecisions() {
	return g_decisions;
}

} // namespace vangers::core
