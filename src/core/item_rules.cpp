#include "item_rules.h"

namespace vangers::core {

bool TickItemTimer(int &time) {
	if (time > 0) {
		--time;
	}
	return time <= 0;
}

int HalveScale(int original_scale_size) {
	return original_scale_size / 2;
}

int SelectWeapon(int slot_size, const WeaponCandidate *candidates, int count) {
	if (candidates == nullptr || count <= 0) {
		return -1;
	}
	int selected = -1;
	int best_size = 0;
	int best_power = 0;
	for (int i = 0; i < count; ++i) {
		const WeaponCandidate &candidate = candidates[i];
		if (candidate.size_id < best_size || candidate.power < best_power) {
			continue;
		}
		if (candidate.size_id > 0) {
			if (candidate.size_id <= slot_size) {
				selected = i;
				best_size = candidate.size_id;
				best_power = candidate.power;
			}
		} else if (slot_size == 0) {
			selected = i;
			best_size = 0;
			best_power = candidate.power;
		}
	}
	return selected;
}

int WeaponRate(int power, int wait_time) {
	if (wait_time == 0) {
		return power;
	}
	return power / wait_time;
}

bool AllGunsEmpty(int empty_slots, int occupied_slots) {
	return empty_slots == occupied_slots;
}

bool CanStartGunFire(bool ready, bool beebonation, bool external_draw) {
	return ready && !beebonation && external_draw;
}

GunTargetSource SelectGunTargetSource(
	bool active,
	bool locator_present,
	bool ai_target_present
) {
	if (active) {
		return locator_present ? GunTargetSource::Locator : GunTargetSource::None;
	}
	return ai_target_present ? GunTargetSource::Ai : GunTargetSource::None;
}

int PlanGunTapeCount(bool control_mode, int tape_size) {
	return control_mode ? tape_size : 1;
}

GunSlotTickPlan PlanGunSlotTick(
	bool fire_status,
	bool wait_status,
	int time,
	int wait_time
) {
	GunSlotTickPlan plan;
	if (fire_status) {
		plan.fire = true;
		plan.time = 0;
		return plan;
	}
	if (wait_status) {
		plan.time = time + 1;
		plan.ready = plan.time > wait_time;
		return plan;
	}
	plan.time = time;
	return plan;
}

GunAmmoAction DecideGunAmmo(int ammo, bool primary_available, bool secondary_available) {
	if (ammo > 0) {
		return GunAmmoAction::Fire;
	}
	if (primary_available) {
		return GunAmmoAction::ReloadPrimary;
	}
	if (secondary_available) {
		return GunAmmoAction::ReloadSecondary;
	}
	return GunAmmoAction::None;
}

bool CanTerminatorFire(bool ground_contact) {
	return ground_contact;
}

TerminatorAmmoOutcome PlanTerminatorAmmoOut(int ammo, bool has_spare) {
	if (ammo > 0) {
		return TerminatorAmmoOutcome::None;
	}
	return has_spare ? TerminatorAmmoOutcome::ReplaceSpare
					 : TerminatorAmmoOutcome::Close;
}

BeebbanozaShot PlanBeebbanozaShot(bool active_gamer, int hot_bugs) {
	if (!active_gamer) {
		return BeebbanozaShot::Fire;
	}
	return hot_bugs > 5 ? BeebbanozaShot::SpendFiveAndFire : BeebbanozaShot::None;
}

GunDeviceTimerAction PlanGunDeviceTimer(
	bool expired,
	bool charged_device,
	bool empty_device
) {
	if (expired && charged_device) {
		return GunDeviceTimerAction::Discharge;
	}
	if (empty_device) {
		return GunDeviceTimerAction::Charge;
	}
	return GunDeviceTimerAction::None;
}

bool InventoryGrantAllowed(bool raffa) {
	return !raffa;
}

bool InventoryGrantsRadar(bool killer, bool caravan, bool ranger, bool thief) {
	return killer || caravan || ranger || thief;
}

bool InventoryGrantsCopte(bool roll_zero, bool item_here) {
	return roll_zero && item_here;
}

HypnotiseDevicePlan PlanHypnotiseDevice(
	bool amputator,
	bool degradator,
	bool expired
) {
	HypnotiseDevicePlan plan;
	plan.hold = amputator || degradator;
	if (!plan.hold || !expired) {
		return plan;
	}
	plan.deform = true;
	plan.reset_scale = degradator;
	plan.release_control = amputator;
	plan.discharge = true;
	return plan;
}

FunctionExpiryPlan PlanFunctionExpiry(
	bool palladium,
	bool molerizator,
	bool scale,
	bool unvisible,
	bool prepassage,
	bool beeb_nation,
	bool beebos_dance,
	bool open_spods,
	bool item_fall
) {
	FunctionExpiryPlan plan;
	plan.stop_barrier = palladium;
	plan.clear_molerizator = molerizator;
	plan.restore_scale = scale;
	plan.normal_draw = unvisible;
	plan.restore_external_draw = prepassage;
	plan.unconvert_beeb = beeb_nation;
	plan.clear_insect_target = beebos_dance;
	plan.enable_xplo = open_spods;
	plan.drop_devices = item_fall;
	return plan;
}

GunDeviceOutPlan PlanGunDeviceOut(
	bool timer_active,
	bool amputator,
	bool degradator
) {
	GunDeviceOutPlan plan;
	plan.create_deform = timer_active && (amputator || degradator);
	plan.restore_scale = plan.create_deform && degradator;
	return plan;
}

int DeviceArchimedean(bool kernoboo_or_pipetka) {
	return kernoboo_or_pipetka ? 255 : 0;
}

bool DeviceModulationForPassenger(bool passenger_good) {
	return passenger_good;
}

bool DeviceCreatesArtefactTarget(bool protractor_family) {
	return protractor_family;
}

} // namespace vangers::core
