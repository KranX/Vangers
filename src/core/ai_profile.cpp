#include "ai_profile.h"

#include "reward_rules.h"

#include <initializer_list>

namespace vangers::core {

namespace {

AiProfile MakeProfile(
	AiAction action,
	AiItem first_item,
	std::initializer_list<AiFactor> factors
) {
	AiProfile profile;
	profile.action = action;
	profile.first_item = first_item;
	for (AiFactor factor : factors) {
		profile.factors[profile.factor_count++] = factor;
	}
	return profile;
}

} // namespace

AiProfile ChooseAiProfile(
	int shape,
	bool raffa_gun,
	AiStatus status,
	bool glorx_cycle,
	bool glorx_cycle_one,
	bool farmer_roll_zero
) {
	switch (shape) {
	case VangerShapeGamerSlave:
		return MakeProfile(
			AiAction::Brake,
			AiItem::None,
			{AiFactor::Transport, AiFactor::AlarmNormal, AiFactor::TargetMono, AiFactor::Other}
		);
	case VangerShapeGamer:
		return MakeProfile(
			AiAction::Auto,
			AiItem::None,
			{AiFactor::Killer, AiFactor::AlarmGamer, AiFactor::TargetMono, AiFactor::OtherGamer}
		);
	case VangerShapeKiller:
		return MakeProfile(
			AiAction::Ranger,
			AiItem::None,
			{AiFactor::Killer, AiFactor::AlarmFreezer, AiFactor::TargetMono, AiFactor::Other}
		);
	case VangerShapeThief:
		return MakeProfile(
			AiAction::Thief,
			AiItem::None,
			{AiFactor::Thief, AiFactor::AlarmFunk, AiFactor::TargetMono, AiFactor::Other}
		);
	default:
		break;
	}

	if (raffa_gun) {
		return MakeProfile(
			AiAction::Racer,
			AiItem::None,
			{AiFactor::Transport, AiFactor::AlarmFunk, AiFactor::TargetMono, AiFactor::Other}
		);
	}

	switch (status) {
	case AiStatus::Race:
		return MakeProfile(
			AiAction::Racer,
			AiItem::Eleech,
			{AiFactor::Racer, AiFactor::AlarmNormal, AiFactor::TargetMono, AiFactor::Other}
		);
	case AiStatus::RaceHunter:
		return MakeProfile(
			AiAction::Racer,
			AiItem::Weezyk,
			{AiFactor::Racer, AiFactor::AlarmNormal, AiFactor::TargetMono, AiFactor::Other}
		);
	case AiStatus::Other:
		break;
	}

	if (glorx_cycle && farmer_roll_zero) {
		return MakeProfile(
			AiAction::Farmer,
			glorx_cycle_one ? AiItem::Pipetka : AiItem::Kernoboo,
			{AiFactor::Racer, AiFactor::AlarmNormal, AiFactor::TargetMono, AiFactor::Other}
		);
	}

	if (shape == VangerShapeRanger) {
		return MakeProfile(
			AiAction::Ranger,
			AiItem::None,
			{AiFactor::Ranger, AiFactor::AlarmFreezer, AiFactor::TargetFreezer, AiFactor::Other}
		);
	}

	return MakeProfile(
		AiAction::Slave,
		AiItem::None,
		{AiFactor::Transport, AiFactor::AlarmNormal, AiFactor::TargetMono, AiFactor::Other}
	);
}

} // namespace vangers::core
