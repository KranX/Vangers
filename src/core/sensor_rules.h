#ifndef VANGERS_CORE_SENSOR_RULES_H
#define VANGERS_CORE_SENSOR_RULES_H

namespace vangers::core {

// Legacy trap/explosion area: only positive distances strictly inside the
// radius are affected.
bool TrapTriggers(int distance, int radius);

// Impulse falls off as base * (radius - distance) / distance. Callers must
// check TrapTriggers first; out-of-range distances return zero.
int TrapImpulse(int distance, int radius, int base_impulse);

} // namespace vangers::core

#endif // VANGERS_CORE_SENSOR_RULES_H
