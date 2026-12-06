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

} // namespace vangers::core

#endif // VANGERS_CORE_ITEM_RULES_H
