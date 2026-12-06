#include "vanger_rules.h"

namespace vangers::core {

namespace {

VangerEventDecision Noop() {
	return {VangerEventAction::None, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
}

} // namespace

VangerEventDecision DecideVangerEvent(VangerEvent event, bool is_gamer) {
	switch (event) {
	case VangerEvent::Thief:
		return {VangerEventAction::ThiefEscave, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
	case VangerEvent::ThiefFromShop:
		return {VangerEventAction::ThiefShop, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
	case VangerEvent::GoFromEscave:
		return {VangerEventAction::GoFromEscave, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
	case VangerEvent::GoFromSpot:
		return {VangerEventAction::GoFromSpot, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
	case VangerEvent::GoCirt:
		return {VangerEventAction::GoCirt, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
	case VangerEvent::GoNewEscave:
		if (is_gamer) {
			return {VangerEventAction::None, VangerEventStatus::GoNewEscave, VangerEventTimer::Unchanged, false};
		}
		return {VangerEventAction::GoNewEscave, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
	case VangerEvent::SpotArrival:
		if (is_gamer) {
			return {VangerEventAction::SpotArrival, VangerEventStatus::Shopping, VangerEventTimer::Loc, false};
		}
		return {
			VangerEventAction::SpotArrival,
			VangerEventStatus::SpotSleeping,
			VangerEventTimer::Unchanged,
			false,
		};
	case VangerEvent::EscaveArrival:
		if (is_gamer) {
			return {VangerEventAction::EscaveArrival, VangerEventStatus::Shopping, VangerEventTimer::Loc, false};
		}
		return {
			VangerEventAction::EscaveArrival,
			VangerEventStatus::EscaveSleeping,
			VangerEventTimer::Unchanged,
			false,
		};
	case VangerEvent::PassageArrival:
		return {
			VangerEventAction::None,
			VangerEventStatus::PassageGap,
			is_gamer ? VangerEventTimer::One : VangerEventTimer::PassageGap,
			!is_gamer,
		};
	case VangerEvent::AimArrival:
		return {VangerEventAction::AimArrival, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
	case VangerEvent::GoNewWorld:
		return {VangerEventAction::None, VangerEventStatus::GoNewWorld, VangerEventTimer::Unchanged, false};
	case VangerEvent::Fatality:
		return {VangerEventAction::Destroy, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
	default:
		return Noop();
	}
}

} // namespace vangers::core
