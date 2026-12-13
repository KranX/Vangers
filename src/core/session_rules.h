#ifndef VANGERS_CORE_SESSION_RULES_H
#define VANGERS_CORE_SESSION_RULES_H

namespace vangers::core {

// Logical result of the main-menu screen. The RTO layer still owns loading,
// video, timing and transitions; this only decides whether the menu exits the
// game or starts a new session.
enum class MainMenuAction {
	Quit,
	NewGame,
};

MainMenuAction PlanMainMenuExit(bool quit);

} // namespace vangers::core

#endif // VANGERS_CORE_SESSION_RULES_H
