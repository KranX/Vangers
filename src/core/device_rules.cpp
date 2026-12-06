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

} // namespace vangers::core
