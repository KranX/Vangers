#ifndef VANGERS_CORE_GAMEPLAY_DECISIONS_H
#define VANGERS_CORE_GAMEPLAY_DECISIONS_H

#include "bunch_rules.h"
#include "combat_rules.h"
#include "diagen_rules.h"
#include "mech_trade.h"
#include "session_rules.h"
#include "vanger_rules.h"

#include <functional>
#include <optional>

namespace vangers::core {

// Result of AdvanceTabuTask; the legacy API reports completion through a
// pointer, so the hook carries both values explicitly.
struct TabuTaskAdvance {
	int real_count = 0;
	bool completed = false;
};

// Optional Lua-backed implementations for pure decision functions. A hook is
// called only when the current host installed one; returning std::nullopt (or
// leaving the hook empty) falls back to the C++ implementation. This keeps the
// legacy game path intact when scripting is off or a module fails.
struct GameplayDecisions {
	std::function<std::optional<VangerEventDecision>(VangerEvent, bool)> decide_vanger_event;
	std::function<std::optional<BunchCycleTransition>(bool, int, int, int, bool, bool, bool)>
		tick_bunch_cycle;
	std::function<std::optional<bool>(bool, bool)> can_receive_cult_goods;
	std::function<std::optional<TabuTaskAdvance>(int, int, int)> advance_tabu_task;
	std::function<std::optional<DamageResult>(int, int, int, int, int, bool)>
		apply_bullet_damage;
	std::function<std::optional<int>(int, int)> apply_collision_damage;
	std::function<std::optional<MechTradePrice>(int, int, int, int, int, bool, bool)>
		adjust_mech_trade_price;
	std::function<std::optional<MechTradePrice>(int, int, bool)> clamp_mech_trade_price;
	std::function<std::optional<DialogSpecialPhrase>(
		DialogSpecialRequest,
		const DialogSpecialView &
	)>
		select_dialog_special_phrase;
	std::function<std::optional<EmuQuantAction>(bool, bool, bool, bool)> plan_emu_quant;
	std::function<std::optional<ExitDestination>(bool, bool, bool)> plan_escave_exit;
	std::function<std::optional<ExitDestination>(bool, bool, bool)> plan_spot_exit;
	std::function<std::optional<bool>(bool, bool)> can_shift_vanger_orders;
	std::function<std::optional<MainMenuAction>(bool)> plan_main_menu_exit;
};

// Installs the active decision set. Passing nullptr restores the pure C++
// implementations. The pointer is owned by the caller and must stay valid
// while installed.
void SetGameplayDecisions(const GameplayDecisions *decisions);
const GameplayDecisions *CurrentGameplayDecisions();

} // namespace vangers::core

#endif // VANGERS_CORE_GAMEPLAY_DECISIONS_H
