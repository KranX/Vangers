#ifndef VANGERS_CORE_AI_PROFILE_H
#define VANGERS_CORE_AI_PROFILE_H

namespace vangers::core {

// Legacy AI_ACTION_* values used by InitAI.
enum class AiAction {
	Brake = 0,
	Auto = 1,
	Slave = 3,
	Racer = 4,
	Farmer = 5,
	Ranger = 6,
	Thief = 7,
};

// Legacy AI_FACTOR_* values. The order inside AiProfile matters because
// FactorOpen overwrites profile fields.
enum class AiFactor {
	AlarmFreezer = 0,
	AlarmNormal = 1,
	AlarmFunk = 2,
	TargetMono = 3,
	TargetFreezer = 4,
	Other = 5,
	Racer = 6,
	Ranger = 7,
	Thief = 8,
	Killer = 9,
	Transport = 10,
	OtherGamer = 11,
	AlarmGamer = 12,
};

enum class AiItem {
	None = -1,
	Eleech,
	Kernoboo,
	Pipetka,
	Weezyk,
};

enum class AiStatus {
	Other,
	Race,
	RaceHunter,
};

struct AiProfile {
	int vanger_radius = 400;
	int item_radius = 400;
	AiItem first_item = AiItem::None;
	AiItem second_item = AiItem::None;
	AiAction action = AiAction::Auto;
	AiFactor factors[4] = {};
	int factor_count = 0;
};

// InitAI shape/profile decision. `glorx_cycle` is the caller's
// CurrentWorld/cycle condition and `farmer_roll_zero` is RND(3)==0, which the
// caller evaluates only when this function can take the farmer branch.
AiProfile ChooseAiProfile(
	int shape,
	bool raffa_gun,
	AiStatus status,
	bool glorx_cycle,
	bool glorx_cycle_one,
	bool farmer_roll_zero
);

} // namespace vangers::core

#endif // VANGERS_CORE_AI_PROFILE_H
