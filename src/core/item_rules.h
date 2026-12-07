#ifndef VANGERS_CORE_ITEM_RULES_H
#define VANGERS_CORE_ITEM_RULES_H

namespace vangers::core {

// Item/device effect timer: decrement while positive and report expiry when the
// counter reaches zero (or was already non-positive).
bool TickItemTimer(int &time);

// Degradator hypnotise effect: the mech is rendered at half scale.
int HalveScale(int original_scale_size);

struct WeaponCandidate {
	int size_id = 0;
	int power = 0;
};

// Legacy gun-slot selection: consider candidates in device-list order, prefer
// the smallest fitting size id and break ties by the later candidate with the
// same power. Returns the selected index or -1.
int SelectWeapon(int slot_size, const WeaponCandidate *candidates, int count);

// Per-tick weapon contribution: power / wait_time, or plain power when the
// wait time is zero.
int WeaponRate(int power, int wait_time);

// Legacy LowAmmo latch: true when every occupied gun slot is empty.
bool AllGunsEmpty(int empty_slots, int occupied_slots);

// GunSlot::Fire/RemoteFire precheck.
bool CanStartGunFire(bool ready, bool beebonation, bool external_draw);

enum class GunTargetSource {
	None,
	Locator,
	Ai,
};

// GunSlot::Quant rocket-like target choice: the active gamer uses the locator,
// remote/AI owners use their AI target.
GunTargetSource SelectGunTargetSource(
	bool active,
	bool locator_present,
	bool ai_target_present
);

// GunSlot::Quant jump-ball tape: control mode spawns TapeSize balls, other
// modes spawn one.
int PlanGunTapeCount(bool control_mode, int tape_size);

struct GunSlotTickPlan {
	bool fire = false;
	int time = 0;
	bool ready = false;
};

// GunSlot::Quant fire/wait phase: a firing slot consumes the shot and resets
// its timer; a waiting slot advances and becomes ready past WaitTime.
GunSlotTickPlan PlanGunSlotTick(
	bool fire_status,
	bool wait_status,
	int time,
	int wait_time
);

enum class GunAmmoAction {
	None,
	Fire,
	ReloadPrimary,
	ReloadSecondary,
};

// Ammo gate for guns with a primary/secondary ammo device (Speetle) or only a
// primary one (Crustest). A non-positive ammo count requests a reload.
GunAmmoAction DecideGunAmmo(int ammo, bool primary_available, bool secondary_available);

// Terminator only fires while the owner touches the ground.
bool CanTerminatorFire(bool ground_contact);

enum class TerminatorAmmoOutcome {
	None,
	ReplaceSpare,
	Close,
};

// After a Terminator shot, an empty magazine swaps in another Terminator device
// or destroys the gun and closes the slot.
TerminatorAmmoOutcome PlanTerminatorAmmoOut(int ammo, bool has_spare);

enum class BeebbanozaShot {
	None,
	Fire,
	SpendFiveAndFire,
};

// GunSlot::Fire for ACI_BEEBBANOZA_BLOCKADE: an active gamer needs more than
// five hot bugs and spends five per shot; every other owner fires for free.
BeebbanozaShot PlanBeebbanozaShot(bool active_gamer, int hot_bugs);

enum class GunDeviceTimerAction {
	None,
	Discharge,
	Charge,
};

// GunDevice::Quant: an expired charged device becomes empty; an empty device
// recharges while its timer runs.
GunDeviceTimerAction PlanGunDeviceTimer(
	bool expired,
	bool charged_device,
	bool empty_device
);

// uvsVanger::addInventory: raffa mechs get no starting inventory; radar is
// granted to killer/caravan/ranger/thief, and the copte rig only when its
// RND(3) is zero and the town stocks it.
bool InventoryGrantAllowed(bool raffa);
bool InventoryGrantsRadar(bool killer, bool caravan, bool ranger, bool thief);
bool InventoryGrantsCopte(bool roll_zero, bool item_here);

// Legacy rejection sampler: draw an index until the shop stocks that type.
// `next_index` returns 0..count-1; `is_stocked` tests the type.
template <typename NextIndex, typename IsStocked>
int SelectStockedSlot(NextIndex next_index, int count, IsStocked is_stocked) {
	if (count <= 0) {
		return -1;
	}
	for (;;) {
		const int index = next_index(count);
		if (index >= 0 && index < count && is_stocked(index)) {
			return index;
		}
	}
}

struct KillerLoadout {
	int heavy = 1;
	int light = 2;
	int ammo = 10;
};

constexpr KillerLoadout kKillerLoadout{};

struct HypnotiseDevicePlan {
	bool hold = false;
	bool deform = false;
	bool reset_scale = false;
	bool release_control = false;
	bool discharge = false;
};

// GunDevice::DeviceQuant HYPNOTISE branch: amputator holds traction, degradator
// halves scale every tick; expiry deforms, restores and discharges the device.
HypnotiseDevicePlan PlanHypnotiseDevice(
	bool amputator,
	bool degradator,
	bool expired
);

struct FunctionExpiryPlan {
	bool stop_barrier = false;
	bool clear_molerizator = false;
	bool restore_scale = false;
	bool normal_draw = false;
	bool restore_external_draw = false;
	bool unconvert_beeb = false;
	bool clear_insect_target = false;
	bool enable_xplo = false;
	bool drop_devices = false;
};

// VangerFunctionType::Quant expiry (Time <= 0): each function id clears its
// state. The engine maps the id to one of these flags.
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
);

struct GunDeviceOutPlan {
	bool restore_scale = false;
	bool create_deform = false;
};

// GunDevice::DeviceOut while its timer runs: amputator creates a deform;
// degradator first restores the owner scale, then creates the deform.
GunDeviceOutPlan PlanGunDeviceOut(
	bool timer_active,
	bool amputator,
	bool degradator
);

// StuffObject presence visuals: kernoboo/pipetka use archimedean 255, the
// passenger goods enable device modulation, and protractor-family devices
// create an artefact target.
int DeviceArchimedean(bool kernoboo_or_pipetka);
bool DeviceModulationForPassenger(bool passenger_good);
bool DeviceCreatesArtefactTarget(bool protractor_family);

} // namespace vangers::core

#endif // VANGERS_CORE_ITEM_RULES_H
