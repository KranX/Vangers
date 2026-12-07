#include "device_rules.h"

namespace vangers::core {

DeviceCheck CheckDevicePreconditions(const DeviceInstallState &state) {
	if (state.is_protractor && state.threall_destroy) {
		return DeviceCheck::Out;
	}
	if (state.is_seed_device && state.seed_stack_available) {
		return DeviceCheck::Add;
	}
	if (state.armor <= 0 || state.energy <= state.drop_energy) {
		return DeviceCheck::Out;
	}
	return DeviceCheck::In;
}

DeviceCheck CheckDeviceInstall(const DeviceInstallState &state) {
	const DeviceCheck preconditions = CheckDevicePreconditions(state);
	if (preconditions != DeviceCheck::In) {
		return preconditions;
	}
	if (!state.active) {
		if (state.ai_stuff_resolved || state.utility_device) {
			return DeviceCheck::In;
		}
		return DeviceCheck::Out;
	}
	return state.pickup_allowed ? DeviceCheck::In : DeviceCheck::Out;
}

DeviceDetachPlan
PlanDeviceDetach(DeviceDetachKind kind, bool active, bool automat, bool below_safe_cap) {
	DeviceDetachPlan plan;
	plan.change_dominance = active;
	plan.close_matching_gun = !active;
	switch (kind) {
	case DeviceDetachKind::Phlegma:
		if (below_safe_cap) {
			plan.effect = DeviceDetachEffect::KillLiveWeezyks;
		}
		break;
	case DeviceDetachKind::Weezyk:
		plan.effect = DeviceDetachEffect::DeadSelfWeezyk;
		break;
	case DeviceDetachKind::Toxick:
		if (below_safe_cap) {
			plan.effect = DeviceDetachEffect::KillLiveEleechs;
		}
		break;
	case DeviceDetachKind::Eleech:
		plan.effect = DeviceDetachEffect::DeadSelfEleech;
		break;
	case DeviceDetachKind::Protractor:
		plan.effect = DeviceDetachEffect::ClearProtractor;
		break;
	case DeviceDetachKind::Messiah:
		plan.effect = DeviceDetachEffect::ClearMessiah;
		break;
	case DeviceDetachKind::Peelot:
		if (active && automat) {
			plan.effect = DeviceDetachEffect::DisableAutomatics;
		}
		break;
	case DeviceDetachKind::Other:
		break;
	}
	return plan;
}

} // namespace vangers::core
