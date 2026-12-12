#ifndef VANGERS_CORE_DEVICE_RULES_H
#define VANGERS_CORE_DEVICE_RULES_H

namespace vangers::core {

enum class DeviceCheck {
	Out = 0,
	In = 1,
	Add = 2,
};

// Semantic device-install state. The units layer maps legacy item/ActInt ids
// to these flags so the rule stays independent of the old enums.
struct DeviceInstallState {
	bool is_protractor = false;
	bool threall_destroy = false;
	bool is_seed_device = false;
	bool seed_stack_available = false;
	int armor = 0;
	int energy = 0;
	int drop_energy = 0;
	bool active = false;
	bool ai_stuff_resolved = false;
	bool utility_device = false;
	bool pickup_allowed = false;
};

// Gates that must pass before the active pickup probe or AI resolve consume:
//   Out   - rejected immediately;
//   Add   - seed stacks into an existing device;
//   In    - preconditions passed, continue with the full check.
DeviceCheck CheckDevicePreconditions(const DeviceInstallState &state);

// Full CheckInDevice decision. For active units pickup_allowed must already be
// probed; for inactive units ai_stuff_resolved must reflect the pending order.
DeviceCheck CheckDeviceInstall(const DeviceInstallState &state);

// CheckOutDevice item kinds, mapped from the legacy ACI ids by the units layer.
enum class DeviceDetachKind {
	Other,
	Phlegma,
	Weezyk,
	Toxick,
	Eleech,
	Protractor,
	Messiah,
	Peelot,
};

enum class DeviceDetachEffect {
	None,
	KillLiveWeezyks,
	DeadSelfWeezyk,
	KillLiveEleechs,
	DeadSelfEleech,
	ClearProtractor,
	ClearMessiah,
	DisableAutomatics,
};

struct DeviceDetachPlan {
	bool change_dominance = false;
	bool close_matching_gun = false;
	DeviceDetachEffect effect = DeviceDetachEffect::None;
};

// CheckOutDevice plan. `below_safe_cap` mirrors the legacy SAFE_STUFF_MAX
// comparison for phlegma/toxick (matching count <= 3). The caller keeps the
// legacy device-list scans and engine side effects.
DeviceDetachPlan
PlanDeviceDetach(DeviceDetachKind kind, bool active, bool automat, bool below_safe_cap);

} // namespace vangers::core

#endif // VANGERS_CORE_DEVICE_RULES_H
