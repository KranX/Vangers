#ifndef VANGERS_CORE_ITEM_RULES_H
#define VANGERS_CORE_ITEM_RULES_H

namespace vangers::core {

// Item/device effect timer: decrement while positive and report expiry when the
// counter reaches zero (or was already non-positive).
bool TickItemTimer(int &time);

// Degradator hypnotise effect: the mech is rendered at half scale.
int HalveScale(int original_scale_size);

} // namespace vangers::core

#endif // VANGERS_CORE_ITEM_RULES_H
