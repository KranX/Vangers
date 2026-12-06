#ifndef VANGERS_CORE_ARMOR_RULES_H
#define VANGERS_CORE_ARMOR_RULES_H

namespace vangers::core {

// AI low-armor alarm threshold: ArmorAlarm = 2 * MaxArmor / 3.
int ArmorAlarmThreshold(int max_armor);

// LowArmor is raised strictly below the alarm threshold.
bool IsLowArmor(int armor, int max_armor);

// Repair by an explicit step, clamped to [0, max_armor].
int RepairArmor(int armor, int max_armor, int step);

// Gluek repair adds 10 << 16 fixed-point armor per tick, capped at max.
int RepairGluekArmor(int armor, int max_armor);

} // namespace vangers::core

#endif // VANGERS_CORE_ARMOR_RULES_H
