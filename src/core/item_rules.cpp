#include "item_rules.h"

#include <cmath>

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

int WeaponAttackRange(int lifetime, double frame_normal, int speed) {
	return static_cast<int>(std::round(lifetime * frame_normal * speed));
}

int PackVangerShellStatus(int energy, int max_energy, int armor, int max_armor) {
	if (max_energy <= 0 || max_armor <= 0) {
		return armor > 0 ? 16 : 0;
	}
	int status = (15 * energy / max_energy) | ((15 * armor / max_armor) << 4);
	if (armor > 0) {
		status |= 16;
	}
	return status;
}

MoleSensorPlan PlanMoleSensor(
	int mole_on,
	int last_mole,
	int sensor_enable,
	int enable_ticks,
	int radius
) {
	MoleSensorPlan plan;
	plan.sensor_enable = sensor_enable;
	if (last_mole == 256 && mole_on != 256) {
		const int max_radius = radius < 40 ? radius : 40;
		plan.set_point2 = true;
		plan.point2_radius = max_radius;
		plan.set_sensor_enable = true;
		plan.sensor_enable = enable_ticks;
		return plan;
	}
	if (sensor_enable > 0) {
		--plan.sensor_enable;
		plan.decrement_sensor = true;
	}
	return plan;
}

MoleTrailPlan PlanMoleTrail(
	bool trail_valid,
	int step,
	int trail_ticks,
	bool moved_from_prev,
	bool moved_from_trail_prev
) {
	MoleTrailPlan plan;
	if (trail_ticks <= 1) {
		plan.immediate = true;
		plan.early_return = true;
		plan.make_mole = moved_from_prev;
		return plan;
	}
	if (!trail_valid) {
		plan.set_prev_prev = true;
		plan.valid = true;
		plan.step = 1;
		if (plan.step < trail_ticks) {
			plan.early_return = true;
			return plan;
		}
	} else {
		plan.step = step + 1;
		if (plan.step < trail_ticks) {
			plan.early_return = true;
			return plan;
		}
	}
	plan.step = 0;
	plan.make_mole = moved_from_trail_prev;
	plan.set_prev_current = true;
	return plan;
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

FunctionActiveMotionPlan PlanFunctionActiveMotion(
	bool jesteroid,
	bool molerizator,
	bool scale_up_id,
	bool scale_down_id,
	bool beebos_dance,
	bool prepassage,
	bool active,
	bool after_signator_delay,
	bool at_signator_start,
	bool molerizator_before_dust,
	bool molerizator_mole_on,
	int z
) {
	FunctionActiveMotionPlan plan;
	if (!active) {
		return plan;
	}
	if (jesteroid && after_signator_delay) {
		plan.jesteroid_impulse = true;
		plan.jesteroid_upward = z < 400;
	}
	if (molerizator) {
		if (after_signator_delay) {
			if (!molerizator_mole_on) {
				plan.molerizator_hold = true;
				plan.molerizator_place = molerizator_before_dust;
			}
		} else if (at_signator_start) {
			plan.molerizator_start = true;
		}
	}
	plan.scale_up = scale_up_id && at_signator_start;
	plan.scale_down = scale_down_id && at_signator_start;
	plan.beebos_target = beebos_dance && at_signator_start;
	plan.prepassage_start = prepassage && at_signator_start;
	return plan;
}

FunctionActiveMechanicsPlan PlanFunctionActiveMechanics(
	bool item_fall,
	bool beeb_nation,
	bool unvisible,
	bool fire_garden,
	bool palladium,
	bool active,
	bool is_active_gamer,
	bool at_sky_quake,
	bool at_sky_quake_delay,
	bool before_sky_quake_delay,
	bool at_signator_start,
	bool fire_garden_step
) {
	FunctionActiveMechanicsPlan plan;
	if (!active) {
		return plan;
	}
	plan.item_fall_quake = item_fall && is_active_gamer && at_sky_quake;
	if (beeb_nation) {
		if (at_sky_quake) {
			plan.beeb_nation_quake = is_active_gamer;
		} else {
			plan.beeb_nation_convert = at_sky_quake_delay;
		}
	}
	if (unvisible) {
		if (at_sky_quake) {
			plan.unvisible_quake = is_active_gamer;
		} else {
			plan.unvisible_cloak = at_sky_quake_delay;
		}
	}
	if (fire_garden) {
		if (before_sky_quake_delay) {
			plan.fire_garden_quake = is_active_gamer && at_sky_quake;
		} else {
			plan.fire_garden_spawn = fire_garden_step;
		}
	}
	plan.palladium_start = palladium && at_signator_start;
	return plan;
}

bool BeebBodyColorFromMechos(int color, BeebBodyColor *result) {
	if (!result) {
		return false;
	}
	switch (color) {
	case 0:
		*result = BeebBodyColor::Green;
		return true;
	case 1:
		*result = BeebBodyColor::Red;
		return true;
	case 2:
		*result = BeebBodyColor::Blue;
		return true;
	case 3:
		*result = BeebBodyColor::Yellow;
		return true;
	case 4:
		*result = BeebBodyColor::Crimson;
		return true;
	case 5:
		*result = BeebBodyColor::Gray;
		return true;
	case 6:
		*result = BeebBodyColor::Rotten;
		return true;
	case 7:
		*result = BeebBodyColor::Material3;
		return true;
	case 8:
		*result = BeebBodyColor::Material1;
		return true;
	case 9:
		*result = BeebBodyColor::Material0;
		return true;
	default:
		return false;
	}
}

EnergyRegenPlan PlanEnergyRegen(
	int energy,
	int max_energy,
	int regen,
	int drop_energy,
	int drop_time,
	int delay_drop,
	bool has_devices,
	bool active
) {
	EnergyRegenPlan plan;
	plan.energy = energy;
	plan.drop_time = drop_time;
	if (energy >= max_energy) {
		plan.energy = max_energy;
		return plan;
	}
	plan.energy = energy + regen;
	if (plan.energy >= max_energy) {
		plan.energy = max_energy;
		return plan;
	}
	plan.drop_time = drop_time - 1;
	if (plan.energy < drop_energy && plan.drop_time <= 0) {
		plan.drop_time = delay_drop;
		plan.discharge = has_devices;
		plan.use_last_device = active;
	}
	return plan;
}

bool ShouldUseGluek(int armor, int max_armor) {
	return armor < max_armor / 2;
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
