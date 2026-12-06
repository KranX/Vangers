#include "core/sensor_rules.h"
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

bool Call(vangers::script::ScriptEngine &engine, const std::string &call, std::string *error) {
	return engine.LoadString(call, "sensor shadow", error);
}

int ActionCode(vangers::core::ElevatorAction action) {
	switch (action) {
	case vangers::core::ElevatorAction::Release:
		return 1;
	case vangers::core::ElevatorAction::Lock:
		return 2;
	case vangers::core::ElevatorAction::CloseDoor:
		return 3;
	case vangers::core::ElevatorAction::None:
		break;
	}
	return 0;
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/devices.lua", &error), "load device rules", error);
	Check(
		engine.LoadString(
			"function devices_trap(distance, radius) devices_flag = "
			"vangers.rules.devices.trap_triggers(distance, radius) and 1 or 0 end; "
			"function devices_impulse(distance, radius, base) devices_value = "
			"vangers.rules.devices.trap_impulse(distance, radius, base) end; "
			"function devices_cyclic(delay, coefficient) devices_value = "
			"vangers.rules.devices.cyclic_delay(delay, coefficient) end; "
			"function devices_open(mode, lock) devices_flag = "
			"vangers.rules.devices.door_can_open(mode, lock) and 1 or 0 end; "
			"function devices_close(mode, lock) devices_flag = "
			"vangers.rules.devices.door_can_close(mode, lock) and 1 or 0 end; "
			"function devices_tiristor(mode, lock, touch) devices_flag = "
			"vangers.rules.devices.tiristor_can_open(mode, lock, touch) and 1 or 0 end; "
			"function devices_cyclic_tick(mode, time, deactive, active, coefficient) "
			"local r = vangers.rules.devices.cyclic_tick(mode, time, deactive, active, "
			"coefficient) devices_mode = r.mode devices_time = r.time "
			"devices_activate = r.activate and 1 or 0 "
			"devices_deactivate = r.deactivate and 1 or 0 "
			"devices_sound = r.sound and 1 or 0 end; "
			"function devices_elevator(use, action, touch, processing, mode) "
			"local r = vangers.rules.devices.tick_elevator(use, action, touch, "
			"processing, mode) devices_action = r == 'release' and 1 or "
			"(r == 'lock' and 2 or (r == 'close_door' and 3 or 0)) end; "
			"function devices_escave(use, processing, mode, last_open) "
			"local r = vangers.rules.devices.tick_escave(use, processing, mode, "
			"last_open) devices_action = r == 'release' and 1 or "
			"(r == 'lock' and 2 or (r == 'close_door' and 3 or 0)) end; "
			"function devices_tiristor_tick(frozen, go_finish, mode, lock, touch) "
			"local r = vangers.rules.devices.tiristor_tick(frozen, go_finish, mode, "
			"lock, touch) devices_mode = r.mode "
			"devices_process = r.process and 1 or 0 "
			"devices_activate = r.activate and 1 or 0 "
			"devices_deactivate = r.deactivate and 1 or 0 "
			"devices_sound = r.sound and 1 or 0 "
			"devices_clear_touch = r.clear_touch and 1 or 0 end",
			"sensor wrappers",
			&error
		),
		"define sensor wrappers",
		error
	);

	const int distances[] = {-5, 0, 1, 2, 49, 50, 99, 100, 101, 199, 200};
	const int radii[] = {0, 1, 2, 50, 100, 200};
	for (int distance : distances) {
		for (int radius : radii) {
			const bool expected = core::TrapTriggers(distance, radius);
			const std::string call = "devices_trap(" + std::to_string(distance) + ", " +
									 std::to_string(radius) + ")";
			if (Call(engine, call, &error)) {
				double actual = 0;
				if (Eval(engine, "devices_flag", &actual, &error)) {
					Check(
						(actual != 0.0) == expected,
						"trap triggers " + call,
						std::to_string(actual) + " != " + (expected ? "1" : "0")
					);
				}
			}

			for (int base : {0, 1, 50, 1000}) {
				const int expected_impulse = core::TrapImpulse(distance, radius, base);
				const std::string impulse_call = "devices_impulse(" +
												 std::to_string(distance) + ", " +
												 std::to_string(radius) + ", " +
												 std::to_string(base) + ")";
				if (!Call(engine, impulse_call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "devices_value", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected_impulse),
					"trap impulse " + impulse_call,
					std::to_string(actual) + " != " + std::to_string(expected_impulse)
				);
			}
		}
	}

	const double coefficients[] = {0.0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0};
	for (int delay = -2; delay <= 5; ++delay) {
		for (double coefficient : coefficients) {
			const int expected = core::CyclicDelayTicks(delay, coefficient);
			const std::string call = "devices_cyclic(" + std::to_string(delay) + ", " +
									 std::to_string(coefficient) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "devices_value", &actual, &error)) {
				continue;
			}
			Check(
				actual == static_cast<double>(expected),
				"cyclic delay " + call,
				std::to_string(actual) + " != " + std::to_string(expected)
			);
		}
	}

	for (int mode = 0; mode <= 8; ++mode) {
		for (int lock = 0; lock <= 4; ++lock) {
			const std::string open_call =
				"devices_open(" + std::to_string(mode) + ", " + std::to_string(lock) + ")";
			if (Call(engine, open_call, &error)) {
				double actual = 0;
				if (Eval(engine, "devices_flag", &actual, &error)) {
					Check(
						(actual != 0.0) == core::DoorCanOpen(mode, lock),
						"door open " + open_call
					);
				}
			}
			const std::string close_call =
				"devices_close(" + std::to_string(mode) + ", " + std::to_string(lock) + ")";
			if (Call(engine, close_call, &error)) {
				double actual = 0;
				if (Eval(engine, "devices_flag", &actual, &error)) {
					Check(
						(actual != 0.0) == core::DoorCanClose(mode, lock),
						"door close " + close_call
					);
				}
			}
			for (int touch = -1; touch <= 2; ++touch) {
				const std::string tiristor_call = "devices_tiristor(" +
					std::to_string(mode) + ", " + std::to_string(lock) + ", " +
					std::to_string(touch) + ")";
				if (!Call(engine, tiristor_call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "devices_flag", &actual, &error)) {
					continue;
				}
				Check(
					(actual != 0.0) == core::TiristorCanOpen(mode, lock, touch),
					"tiristor open " + tiristor_call
				);
			}
		}
	}

	for (int mode = 0; mode <= 4; ++mode) {
		for (int time = 0; time <= 5; ++time) {
			for (int deactive : {0, 1, 3}) {
				for (int active : {0, 2, 4}) {
					for (double coefficient : {0.5, 1.0, 1.5}) {
						const core::CyclicTransition expected =
							core::TickCyclic(mode, time, deactive, active, coefficient);
						const std::string call =
							"devices_cyclic_tick(" + std::to_string(mode) + ", " +
							std::to_string(time) + ", " + std::to_string(deactive) +
							", " + std::to_string(active) + ", " +
							std::to_string(coefficient) + ")";
						if (!Call(engine, call, &error)) {
							continue;
						}
						double actual_mode = 0;
						double actual_time = 0;
						double actual_activate = 0;
						double actual_deactivate = 0;
						double actual_sound = 0;
						if (!Eval(engine, "devices_mode", &actual_mode, &error) ||
							!Eval(engine, "devices_time", &actual_time, &error) ||
							!Eval(engine, "devices_activate", &actual_activate, &error) ||
							!Eval(engine, "devices_deactivate", &actual_deactivate, &error) ||
							!Eval(engine, "devices_sound", &actual_sound, &error)) {
							continue;
						}
						Check(
							actual_mode == expected.mode && actual_time == expected.time &&
								(actual_activate != 0.0) == expected.activate &&
								(actual_deactivate != 0.0) == expected.deactivate &&
								(actual_sound != 0.0) == expected.sound,
							"cyclic tick " + call
						);
					}
				}
			}
		}
	}

	const bool elevator_flags[] = {false, true};
	for (bool use_flag : elevator_flags) {
		for (bool action_flag : elevator_flags) {
			for (bool door_touch : elevator_flags) {
				for (bool door_processing : elevator_flags) {
					for (int mode = 0; mode <= 8; ++mode) {
						const std::string call = "devices_elevator(" +
							std::string(use_flag ? "true" : "false") + ", " +
							(action_flag ? "true" : "false") + ", " +
							(door_touch ? "true" : "false") + ", " +
							(door_processing ? "true" : "false") + ", " +
							std::to_string(mode) + ")";
						if (!Call(engine, call, &error)) {
							continue;
						}
						double actual = 0;
						if (!Eval(engine, "devices_action", &actual, &error)) {
							continue;
						}
						Check(
							actual == static_cast<double>(ActionCode(
										  core::TickElevator(
											  use_flag,
											  action_flag,
											  door_touch,
											  door_processing,
											  mode
										  )
									  )),
							"elevator action " + call
						);
					}
				}
			}
		}
	}

	for (bool use_flag : elevator_flags) {
		for (bool door_processing : elevator_flags) {
			for (bool last_open : elevator_flags) {
				for (int mode = 0; mode <= 8; ++mode) {
					const std::string call = "devices_escave(" +
						std::string(use_flag ? "true" : "false") + ", " +
						(door_processing ? "true" : "false") + ", " +
						std::to_string(mode) + ", " +
						(last_open ? "true" : "false") + ")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double actual = 0;
					if (!Eval(engine, "devices_action", &actual, &error)) {
						continue;
					}
					Check(
						actual == static_cast<double>(ActionCode(
									  core::TickEscave(
										  use_flag,
										  door_processing,
										  mode,
										  last_open
									  )
								  )),
						"escave action " + call
					);
				}
			}
		}
	}

	for (bool frozen : elevator_flags) {
		for (bool go_finish : elevator_flags) {
			for (int mode = 0; mode <= 8; ++mode) {
				for (int lock = 0; lock <= 4; ++lock) {
					for (int touch = -1; touch <= 2; ++touch) {
						const core::TiristorTransition expected =
							core::TickTiristor(frozen, go_finish, mode, lock, touch);
						const std::string call = "devices_tiristor_tick(" +
							std::string(frozen ? "true" : "false") + ", " +
							(go_finish ? "true" : "false") + ", " +
							std::to_string(mode) + ", " + std::to_string(lock) + ", " +
							std::to_string(touch) + ")";
						if (!Call(engine, call, &error)) {
							continue;
						}
						double actual_mode = 0;
						double actual_process = 0;
						double actual_activate = 0;
						double actual_deactivate = 0;
						double actual_sound = 0;
						double actual_clear = 0;
						if (!Eval(engine, "devices_mode", &actual_mode, &error) ||
							!Eval(engine, "devices_process", &actual_process, &error) ||
							!Eval(engine, "devices_activate", &actual_activate, &error) ||
							!Eval(engine, "devices_deactivate", &actual_deactivate, &error) ||
							!Eval(engine, "devices_sound", &actual_sound, &error) ||
							!Eval(engine, "devices_clear_touch", &actual_clear, &error)) {
							continue;
						}
						Check(
							actual_mode == expected.mode &&
								(actual_process != 0.0) == expected.process_flag &&
								(actual_activate != 0.0) == expected.activate &&
								(actual_deactivate != 0.0) == expected.deactivate &&
								(actual_sound != 0.0) == expected.sound &&
								(actual_clear != 0.0) == expected.clear_touch,
							"tiristor tick " + call
						);
					}
				}
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
