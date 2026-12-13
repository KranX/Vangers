#include "session_rules.h"

#include "gameplay_decisions.h"

namespace vangers::core {

MainMenuAction PlanMainMenuExit(bool quit) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->plan_main_menu_exit) {
		if (const auto action = decisions->plan_main_menu_exit(quit)) {
			return *action;
		}
	}
	return quit ? MainMenuAction::Quit : MainMenuAction::NewGame;
}

} // namespace vangers::core
