#ifndef VANGERS_CORE_VANGER_RULES_H
#define VANGERS_CORE_VANGER_RULES_H

namespace vangers::core {

// Mirrors the legacy UVS_EVENT codes handled by uvsVanger::Event.
enum class VangerEvent {
	Death = 1,
	GoSpot,
	GoEscave,
	GoPassage,
	GoFromEscave,
	GoFromSpot,
	GoAim,
	GoCirt,
	GoKill,
	GoCorn,
	GoNewEscave,
	SpotArrival,
	EscaveArrival,
	PassageArrival,
	AimArrival,
	Thief,
	ThiefFromShop,
	GoNewWorld,
	Fatality,
};

enum class VangerEventAction {
	None,
	ThiefEscave,
	ThiefShop,
	GoFromEscave,
	GoFromSpot,
	GoCirt,
	GoNewEscave,
	SpotArrival,
	EscaveArrival,
	AimArrival,
	Destroy,
};

// Only the statuses reachable from uvsVanger::Event.
enum class VangerEventStatus {
	Unchanged,
	GoNewEscave,
	SpotSleeping,
	Shopping,
	EscaveSleeping,
	PassageGap,
	GoNewWorld,
};

enum class VangerEventTimer {
	Unchanged,
	Loc,
	One,
	PassageGap,
};

struct VangerEventDecision {
	VangerEventAction action;
	VangerEventStatus status;
	VangerEventTimer timer;
	bool shift_orders;
};

// Event table for uvsVanger::Event. The gamer branch only differs for
// GO_NEW_ESCAVE, SPOT_ARRIVAL, ESCAVE_ARRIVAL and PASSAGE_ARRIVAL.
VangerEventDecision DecideVangerEvent(VangerEvent event, bool is_gamer);

} // namespace vangers::core

#endif // VANGERS_CORE_VANGER_RULES_H
