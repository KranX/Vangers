#include "core/vanger_rules.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

bool Eval(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double *value,
	std::string *error
) {
	if (!engine.EvaluateNumber(expression, value, error)) {
		Check(false, "evaluate " + expression, *error);
		return false;
	}
	return true;
}

const char *ActionName(vangers::core::VangerEventAction action) {
	using vangers::core::VangerEventAction;
	switch (action) {
	case VangerEventAction::None:
		return "none";
	case VangerEventAction::ThiefEscave:
		return "thief_escave";
	case VangerEventAction::ThiefShop:
		return "thief_shop";
	case VangerEventAction::GoFromEscave:
		return "go_from_escave";
	case VangerEventAction::GoFromSpot:
		return "go_from_spot";
	case VangerEventAction::GoCirt:
		return "go_cirt";
	case VangerEventAction::GoNewEscave:
		return "go_new_escave";
	case VangerEventAction::SpotArrival:
		return "spot_arrival";
	case VangerEventAction::EscaveArrival:
		return "escave_arrival";
	case VangerEventAction::AimArrival:
		return "aim_arrival";
	case VangerEventAction::Destroy:
		return "destroy";
	}
	return "?";
}

const char *StatusName(vangers::core::VangerEventStatus status) {
	using vangers::core::VangerEventStatus;
	switch (status) {
	case VangerEventStatus::Unchanged:
		return "unchanged";
	case VangerEventStatus::GoNewEscave:
		return "go_new_escave";
	case VangerEventStatus::SpotSleeping:
		return "spot_sleeping";
	case VangerEventStatus::Shopping:
		return "shopping";
	case VangerEventStatus::EscaveSleeping:
		return "escave_sleeping";
	case VangerEventStatus::PassageGap:
		return "passage_gap";
	case VangerEventStatus::GoNewWorld:
		return "go_new_world";
	}
	return "?";
}

const char *TimerName(vangers::core::VangerEventTimer timer) {
	using vangers::core::VangerEventTimer;
	switch (timer) {
	case VangerEventTimer::Unchanged:
		return "unchanged";
	case VangerEventTimer::Loc:
		return "loc";
	case VangerEventTimer::One:
		return "one";
	case VangerEventTimer::PassageGap:
		return "passage_gap";
	}
	return "?";
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("universe/vanger.lua", &error), "load vanger rules", error);
	Check(
		engine.LoadString(
			"function vanger_decide(event, gamer) "
			"local d = vangers.universe.vanger.event_decision(event, gamer); "
			"vanger_action = d.action; vanger_status = d.status; "
			"vanger_timer = d.timer; vanger_shift = d.shift_orders and 1 or 0 "
			"end "
			"function vanger_matches(action, status, timer, shift) "
			"return (vanger_action == action and vanger_status == status and "
			"vanger_timer == timer and vanger_shift == (shift and 1 or 0)) and 1 or 0 "
			"end",
			"vanger wrapper",
			&error
		),
		"define vanger wrapper",
		error
	);

	for (int event_code = 1; event_code <= 19; ++event_code) {
		for (bool gamer : {false, true}) {
			const core::VangerEventDecision expected = core::DecideVangerEvent(
				static_cast<core::VangerEvent>(event_code),
				gamer
			);
			const std::string call = "vanger_decide(" + std::to_string(event_code) + ", " +
				(gamer ? "true" : "false") + ")";
			if (!engine.LoadString(call, "vanger decision", &error)) {
				Check(false, "call " + call, error);
				continue;
			}

			const std::string expression = "vanger_matches('" + std::string(ActionName(expected.action)) +
				"', '" + StatusName(expected.status) + "', '" + TimerName(expected.timer) + "', " +
				(expected.shift_orders ? "true" : "false") + ")";
			double actual = 0;
			if (!Eval(engine, expression, &actual, &error)) {
				continue;
			}
			Check(
				actual == 1.0,
				"vanger event shadow " + call,
				"action=" + std::string(ActionName(expected.action)) +
					" status=" + StatusName(expected.status) +
					" timer=" + TimerName(expected.timer)
			);
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
