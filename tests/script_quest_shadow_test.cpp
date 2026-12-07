#include "core/quest_rules.h"
#include "script/script_engine.h"

#include <iostream>
#include <string>
#include <vector>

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

bool NumberIs(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double expected
) {
	std::string error;
	double value = 0;
	if (!engine.EvaluateNumber(expression, &value, &error)) {
		Check(false, "evaluate " + expression, error);
		return false;
	}
	return value == expected;
}

bool EvaluateBool(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	bool *value
) {
	std::string error;
	double number = 0;
	if (!engine.EvaluateNumber(expression, &number, &error)) {
		Check(false, "evaluate " + expression, error);
		return false;
	}
	*value = number != 0;
	return true;
}

std::string Integer(int value) {
	return std::to_string(value);
}

std::string Boolean(bool value) {
	return value ? "true" : "false";
}

std::string LuaCounts(const std::vector<int> &values) {
	std::string text = "{";
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i > 0) {
			text += ",";
		}
		text += std::to_string(values[i]);
	}
	text += "}";
	return text;
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(
		engine.LoadFile(std::string(TEST_SCRIPTS_DIR) + "/universe/quests.lua", &error),
		"load quest rules",
		error
	);

	Check(
		NumberIs(
			engine,
			"vangers.universe.quests.kron.elerec",
			core::KronElerec
		) &&
			NumberIs(engine, "vangers.universe.quests.kron.kern", core::KronKern) &&
			NumberIs(engine, "vangers.universe.quests.kron.zeexl", core::KronZeexL),
		"kron flag constants"
	);
	Check(
		NumberIs(engine, "vangers.universe.quests.tabu_status.good", 2) &&
			NumberIs(engine, "vangers.universe.quests.tabu_status.bad", 4) &&
			NumberIs(engine, "vangers.universe.quests.tabu_status.ok", 16),
		"tabu status constants"
	);

	Check(
		engine.LoadString(
			"function quest_vanger(work, how, matches) "
			"local d = vangers.universe.quests.tabutask_vanger(work, how, matches) "
			"quest_matched = d.matched and 1 or 0 quest_bad = d.bad and 1 or 0 "
			"quest_sleep = d.sleep and 1 or 0 quest_good = d.good and 1 or 0 "
			"quest_ok = d.ok and 1 or 0 quest_town = d.update_town and 1 or 0 "
			"quest_slave = d.bunch_slave and 1 or 0 end",
			"quest vanger wrapper",
			&error
		),
		"define quest vanger wrapper",
		error
	);

	const bool booleans[] = {false, true};
	const int colors[] = {-1, 0, 1, 2, 3};
	const int worlds[] = {0, 1, 2};
	const int cycles[] = {0, 1, 2, 3};
	for (bool race : booleans) {
		for (bool race_hunter : booleans) {
			for (int color : colors) {
				for (int world : worlds) {
					for (int cycle : cycles) {
						const std::string expression =
							"vangers.universe.quests.kill_flag_mask(" + Boolean(race) +
							", " + Boolean(race_hunter) + ", " + Integer(color) + ", " +
							Integer(world) + ", " + Integer(cycle) + ")";
						Check(
							NumberIs(
								engine,
								expression,
								core::BuildKillMask(race, race_hunter, color, world, cycle)
							),
							"kill mask shadow " + expression
						);
					}
				}
			}
		}
	}

	const int need_flags[] = {
		0,
		0x0000000F,
		0x00000010,
		0x00000020,
		0x00000040,
		0x00000080,
		0x000000F0,
		0x00000100,
		0x00000200,
		0x00000400,
		0x00000800,
		0x00000F00,
		0x00000FF0,
		0x00000010 | 0x00000100,
		0x00000010 | 0x00000400,
		0x000000F0 | 0x00000F00,
	};
	const int masks[] = {
		0,
		core::KronElipod,
		core::KronBeebo,
		core::KronZeex,
		core::KronElerec | core::KronElipod,
		core::KronZeexL | core::KronZeex,
		core::KronPip | core::KronBeebo,
		core::KronKern | core::KronZeex,
		core::KronElerec | core::KronPip | core::KronKern | core::KronZeexL |
			core::KronElipod | core::KronBeebo | core::KronZeex,
	};
	for (int need : need_flags) {
		for (int mask : masks) {
			const std::string expression =
				"vangers.universe.quests.kill_flags_match(" + Integer(need) + ", " +
				Integer(mask) + ") and 1 or 0";
			Check(
				NumberIs(
					engine,
					expression,
					core::KillFlagsMatch(need, mask) ? 1 : 0
				),
				"kill flags shadow " + Integer(need) + "/" + Integer(mask)
			);
		}
	}

	for (int real = -2; real <= 5; ++real) {
		for (int item = 0; item <= 6; ++item) {
			for (int delta = -2; delta <= 4; ++delta) {
				bool completed = false;
				const int expected = core::AdvanceTabuTask(real, item, delta, &completed);
				const std::string call =
					"vangers.universe.quests.advance(" + Integer(real) + ", " +
					Integer(item) + ", " + Integer(delta) + ")";
				const std::string detail =
					Integer(real) + "/" + Integer(item) + "/" + Integer(delta);
				Check(
					NumberIs(engine, "select(1, " + call + ")", expected),
					"advance count shadow " + detail
				);
				Check(
					NumberIs(
						engine,
						"(select(2, " + call + ") and 1 or 0)",
						completed ? 1 : 0
					),
					"advance completion shadow " + detail
				);
			}
		}
	}

	for (int luck = -10; luck <= 110; luck += 5) {
		for (int task_luck = -5; task_luck <= 30; task_luck += 5) {
			for (bool good : booleans) {
				const std::string expression =
					"vangers.universe.quests.tabu_luck(" + Integer(luck) + ", " +
					Integer(task_luck) + ", " + Boolean(good) + ")";
				Check(
					NumberIs(
						engine,
						expression,
						core::AdjustTabuTaskLuck(luck, task_luck, good)
					),
					"tabu luck shadow " + expression
				);
			}
		}
	}

	const int param2_values[] = {0, 1, 5, 0x1234};
	const int statuses[] = {1, 2, 4, 8, 16};
	for (int param2 : param2_values) {
		for (int status : statuses) {
			Check(
				NumberIs(
					engine,
					"vangers.universe.quests.mark(" + Integer(param2) + ", " +
						Integer(status) + ")",
					core::MarkTabuTask(param2, status)
				),
				"mark shadow " + Integer(param2) + "/" + Integer(status)
			);
		}
	}

	for (int base = -2; base <= 5; ++base) {
		for (int special = -1; special <= 4; ++special) {
			Check(
				NumberIs(
					engine,
					"vangers.universe.quests.harvest_goods(" + Integer(base) + ", " +
						Integer(special) + ")",
					core::HarvestGoodsCount(base, special)
				),
				"harvest goods shadow " + Integer(base) + "/" + Integer(special)
			);
		}
	}

	for (int count = -2; count <= 10; ++count) {
		Check(
			NumberIs(
				engine,
				"vangers.universe.quests.harvest_reward(" + Integer(count) + ")",
				core::HarvestReward(count)
			),
			"harvest reward shadow " + Integer(count)
		);
	}

	const int prices[] = {-5, 0, 1, 17, 100, 200};
	for (int count = -2; count <= 10; ++count) {
		for (int price : prices) {
			Check(
				NumberIs(
					engine,
					"vangers.universe.quests.race_credits(" + Integer(count) + ", " +
						Integer(price) + ")",
					core::RaceCreditsRefund(count, price)
				),
				"race credits shadow " + Integer(count) + "/" + Integer(price)
			);
		}
	}

	const int shot_flags[] = {
		0x000,
		0x001,
		0x002,
		0x003,
		0x010,
		0x020,
		0x0F0,
		0x100,
		0x200,
		0xF00,
		0x111,
		0xABC,
	};
	for (int need : shot_flags) {
		for (int kron : shot_flags) {
			Check(
				NumberIs(
					engine,
					"(vangers.universe.quests.shot_flags_match(" + Integer(need) + ", " +
						Integer(kron) + ") and 1 or 0)",
					core::ShotFlagsMatch(need, kron) ? 1 : 0
				),
				"shot flags shadow " + Integer(need) + "/" + Integer(kron)
			);
		}
	}

	const int kron_counts[] = {-1, 0, 1, 2, 5};
	const int item_counts[] = {0, 1, 2};
	const int results[] = {-1, 0, 1, 2};
	const int real_counts[] = {-1, 0, 1, 2};
	const int item_types[] = {0, 1, 2};
	for (int kron_count : kron_counts) {
		for (int item_count : item_counts) {
			for (int my_result : results) {
				for (int real_count : real_counts) {
					for (int my_item : item_types) {
						for (int item : item_types) {
							Check(
								NumberIs(
									engine,
									"(vangers.universe.quests.race_task_matches(" +
										Integer(kron_count) + ", " + Integer(item_count) +
										", " + Integer(my_result) + ", " +
										Integer(real_count) + ", " + Integer(my_item) +
										", " + Integer(item) + ") and 1 or 0)",
									core::RaceTaskMatches(
										kron_count,
										item_count,
										my_result,
										real_count,
										my_item,
										item
									)
										? 1
										: 0
								),
								"race task match shadow " + Integer(kron_count) + "/" +
									Integer(item_count) + "/" + Integer(my_result) + "/" +
									Integer(real_count) + "/" + Integer(my_item) + "/" +
									Integer(item)
							);
						}
					}
				}
			}
		}
	}

	for (bool raffa_required : {false, true}) {
		for (int task_param : {-1, 0, 1}) {
			for (int gamer_mech_type : {-1, 0, 1}) {
				for (bool gamer_is_raffa : {false, true}) {
					Check(
						NumberIs(
							engine,
							"(vangers.universe.quests.race_task_mech_allowed(" +
								Boolean(raffa_required) + ", " + Integer(task_param) +
								", " + Integer(gamer_mech_type) + ", " +
								Boolean(gamer_is_raffa) + ") and 1 or 0)",
							core::RaceTaskMechAllowed(
								raffa_required,
								task_param,
								gamer_mech_type,
								gamer_is_raffa
							)
								? 1
								: 0
						),
						"race task mech shadow " + Boolean(raffa_required) + "/" +
							Integer(task_param) + "/" + Integer(gamer_mech_type) + "/" +
							Boolean(gamer_is_raffa)
					);
				}
			}
		}
	}

	Check(
		engine.LoadString(
			"function quest_harvest_finish(place, total, first, luck, all, lampasso, "
			"ogorod) local r = vangers.universe.quests.harvest_finish(place, total, "
			"first, luck, all, lampasso, ogorod) harvest_total = r.total "
			"harvest_first = r.first harvest_luck = r.luck harvest_all = r.all "
			"harvest_counted = r.counted_total and 1 or 0 "
			"harvest_game_type = r.last_game_type "
			"harvest_luck_message = r.luck_message end",
			"harvest finish wrapper",
			&error
		),
		"define harvest finish wrapper",
		error
	);
	for (int place = -1; place <= 8; ++place) {
		for (int total = 0; total <= 8; ++total) {
			for (int first = 0; first <= 1; ++first) {
				for (int luck : {0, 40, 100}) {
					for (int all : {0, 1}) {
						for (bool is_lampasso : {false, true}) {
							for (bool is_ogorod : {false, true}) {
								const core::HarvestFinishUpdate expected =
									core::ApplyHarvestFinish(
										place,
										total,
										first,
										luck,
										all,
										is_lampasso,
										is_ogorod
									);
								const std::string call = "quest_harvest_finish(" +
									Integer(place) + ", " + Integer(total) + ", " +
									Integer(first) + ", " + Integer(luck) + ", " +
									Integer(all) + ", " + Boolean(is_lampasso) + ", " +
									Boolean(is_ogorod) + ")";
								if (!engine.LoadString(call, "harvest finish", &error)) {
									Check(false, "call " + call, error);
									continue;
								}
								double actual_total = 0;
								double actual_first = 0;
								double actual_luck = 0;
								double actual_all = 0;
								double actual_counted = 0;
								double actual_game_type = 0;
								double actual_message = 0;
								std::string eval_error;
								if (!engine.EvaluateNumber("harvest_total", &actual_total, &eval_error) ||
									!engine.EvaluateNumber("harvest_first", &actual_first, &eval_error) ||
									!engine.EvaluateNumber("harvest_luck", &actual_luck, &eval_error) ||
									!engine.EvaluateNumber("harvest_all", &actual_all, &eval_error) ||
									!engine.EvaluateNumber(
										"harvest_counted",
										&actual_counted,
										&eval_error
									) ||
									!engine.EvaluateNumber(
										"harvest_game_type",
										&actual_game_type,
										&eval_error
									) ||
									!engine.EvaluateNumber(
										"harvest_luck_message",
										&actual_message,
										&eval_error
									)) {
									Check(false, "evaluate " + call, eval_error);
									continue;
								}
								Check(
									actual_total == expected.total &&
										actual_first == expected.first &&
										actual_luck == expected.luck &&
										actual_all == expected.all &&
										(actual_counted != 0.0) == expected.counted_total &&
										actual_game_type == expected.last_game_type &&
										actual_message == expected.luck_message,
									"harvest finish shadow " + call
								);
							}
						}
					}
				}
			}
		}
	}

	Check(
		engine.LoadString(
			"function quest_race_finish(has_goods, bzone, podish, is_bzone, eleech, "
			"result, total, first, luck, all) local r = "
			"vangers.universe.quests.race_finish(has_goods, bzone, podish, is_bzone, "
			"eleech, result, total, first, luck, all) race_result = r.result "
			"race_total = r.total race_first = r.first race_luck = r.luck "
			"race_all = r.all race_accepted = r.accepted and 1 or 0 "
			"race_counted = r.counted_total and 1 or 0 "
			"race_game_type = r.last_game_type "
			"race_clear_eleech = r.clear_get_eleech and 1 or 0 "
			"race_message = r.luck_message end",
			"race finish wrapper",
			&error
		),
		"define race finish wrapper",
		error
	);
	for (bool has_goods : {false, true}) {
		for (bool bzone_no_goods : {false, true}) {
			for (bool is_podish : {false, true}) {
				for (bool is_bzone : {false, true}) {
					for (bool get_eleech_goods : {false, true}) {
						for (int race_result : {0, 1, 5, 6, 7}) {
							for (int total : {0, 1, 5}) {
								for (int first : {0, 1}) {
									for (int luck : {0, 100}) {
										const core::RaceFinishUpdate expected =
											core::ApplyRaceFinish(
												has_goods,
												bzone_no_goods,
												is_podish,
												is_bzone,
												get_eleech_goods,
												race_result,
												total,
												first,
												luck,
												0
											);
										const std::string call = "quest_race_finish(" +
											Boolean(has_goods) + ", " +
											Boolean(bzone_no_goods) + ", " +
											Boolean(is_podish) + ", " +
											Boolean(is_bzone) + ", " +
											Boolean(get_eleech_goods) + ", " +
											Integer(race_result) + ", " + Integer(total) +
											", " + Integer(first) + ", " + Integer(luck) +
											", 0)";
										if (!engine.LoadString(call, "race finish", &error)) {
											Check(false, "call " + call, error);
											continue;
										}
										double actual_result = 0;
										double actual_total = 0;
										double actual_first = 0;
										double actual_luck = 0;
										double actual_all = 0;
										double actual_accepted = 0;
										double actual_counted = 0;
										double actual_game_type = 0;
										double actual_clear = 0;
										double actual_message = 0;
										std::string eval_error;
										if (!engine.EvaluateNumber(
												"race_result",
												&actual_result,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"race_total",
												&actual_total,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"race_first",
												&actual_first,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"race_luck",
												&actual_luck,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"race_all",
												&actual_all,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"race_accepted",
												&actual_accepted,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"race_counted",
												&actual_counted,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"race_game_type",
												&actual_game_type,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"race_clear_eleech",
												&actual_clear,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"race_message",
												&actual_message,
												&eval_error
											)) {
											Check(false, "evaluate " + call, eval_error);
											continue;
										}
										Check(
											actual_result == expected.result &&
												actual_total == expected.total &&
												actual_first == expected.first &&
												actual_luck == expected.luck &&
												actual_all == expected.all &&
												(actual_accepted != 0.0) == expected.accepted &&
												(actual_counted != 0.0) ==
													expected.counted_total &&
												actual_game_type ==
													expected.last_game_type &&
												(actual_clear != 0.0) ==
													expected.clear_get_eleech &&
												actual_message == expected.luck_message,
											"race finish shadow " + call
										);
									}
								}
							}
						}
					}
				}
			}
		}
	}

	Check(
		engine.LoadString(
			"function quest_delivery(mode, real, required) "
			"quest_delivery_ok = "
			"vangers.universe.quests.delivery_complete(mode, real, required) "
			"and 1 or 0 end",
			"delivery wrapper",
			&error
		),
		"define delivery wrapper",
		error
	);
	for (int count = 0; count <= 3; ++count) {
		int combinations = 1;
		for (int i = 0; i < count; ++i) {
			combinations *= 3;
		}
		for (int code = 0; code < combinations; ++code) {
			std::vector<int> real(count);
			std::vector<int> required(count);
			int value = code;
			for (int i = 0; i < count; ++i) {
				required[i] = value % 3;
				value /= 3;
			}
			value = code;
			for (int i = 0; i < count; ++i) {
				real[i] = value % 3;
				value /= 3;
			}
			for (bool any : {false, true}) {
				const core::TabuDeliveryMode mode =
					any ? core::TabuDeliveryMode::Any : core::TabuDeliveryMode::All;
				const bool expected = core::TabuDeliveryComplete(
					mode,
					real.data(),
					required.data(),
					count
				);
				const std::string call = "quest_delivery(" +
					std::string(any ? "'any'" : "'all'") + ", " + LuaCounts(real) +
					", " + LuaCounts(required) + ")";
				if (!engine.LoadString(call, "delivery", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual = 0;
				std::string eval_error;
				if (!engine.EvaluateNumber("quest_delivery_ok", &actual, &eval_error)) {
					Check(false, "evaluate " + call, eval_error);
					continue;
				}
				Check(
					(actual != 0.0) == expected,
					"delivery completion shadow " + call
				);
			}
		}
	}

	for (int luck = -10; luck <= 110; ++luck) {
		Check(
			NumberIs(
				engine,
				"vangers.universe.quests.tabu_sale_luck(" + Integer(luck) + ")",
				core::TabuTaskSaleLuck(luck)
			),
			"tabutask sale luck shadow " + Integer(luck)
		);
	}

	for (int work = 0; work <= 2; ++work) {
		for (int how = 0; how <= 2; ++how) {
			for (bool matches : booleans) {
				const core::TabutaskVangerDecision expected =
					core::DecideTabutaskVangerWork(
						static_cast<core::TabutaskVangerWork>(work),
						static_cast<core::TabutaskHow>(how),
						matches
					);
				const std::string call = "quest_vanger(" + Integer(work) + ", " +
					Integer(how) + ", " + (matches ? "true" : "false") + ")";
				if (!engine.LoadString(call, "quest vanger", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				const char *fields[] = {
					"quest_matched",
					"quest_bad",
					"quest_sleep",
					"quest_good",
					"quest_ok",
					"quest_town",
					"quest_slave",
				};
				const bool expected_values[] = {
					expected.matched,
					expected.bad,
					expected.sleep,
					expected.good,
					expected.ok,
					expected.update_town,
					expected.bunch_slave,
				};
				bool ok = true;
				for (int field = 0; field < 7; ++field) {
					double actual = 0;
					if (!engine.EvaluateNumber(fields[field], &actual, &error)) {
						ok = false;
						break;
					}
					if ((actual != 0.0) != expected_values[field]) {
						ok = false;
						break;
					}
				}
				Check(ok, "tabutask vanger shadow " + call);
			}
		}
	}

	Check(
		engine.LoadString(
			"function quest_erase(active, target, work) "
			"local p = vangers.universe.quests.plan_erase(active, target, work) "
			"quest_active = p.active and 1 or 0 "
			"quest_resolution = p.resolution "
			"quest_demote = p.demote_target and 1 or 0 end; "
			"function quest_cycle(param1, cycle, active, target, work, water) "
			"local p = vangers.universe.quests.plan_cycle_event("
			"param1, cycle, active, target, work, water) "
			"quest_triggers = p.triggers and 1 or 0 "
			"quest_resolution = p.resolution "
			"quest_demote = p.demote_target and 1 or 0 end; "
			"function quest_activation(work, in_escave) "
			"local p = vangers.universe.quests.plan_activation(work, in_escave) "
			"quest_go_new = p.go_new_escave and 1 or 0 "
			"quest_target = p.target "
			"quest_position = p.position "
			"quest_inventory = p.add_inventory and 1 or 0 "
			"quest_free = p.free_movement and 1 or 0 end; "
			"function quest_tabutask_item(is_task, high, status) "
			"local p = vangers.universe.quests.plan_tabutask_item("
			"is_task, high, status) "
			"quest_activate = p.activate and 1 or 0 "
			"quest_pending = p.pending and 1 or 0 end; "
			"function quest_good_coef(param) quest_value = "
			"vangers.universe.quests.good_price_coefficient(param) end; "
			"function quest_cash(id, task_id, count, atype, good) quest_flag = "
			"vangers.universe.quests.tabutask_cash_eligible("
			"id, task_id, count, atype, good) and 1 or 0 end; "
			"function quest_clear_start(item, goods) quest_flag = "
			"vangers.universe.quests.race_end_clears_start_item(item, goods) "
			"and 1 or 0 end; "
			"function quest_arrest_treasure(treasure, escave) quest_flag = "
			"vangers.universe.quests.arrest_treasure_to_shop(treasure, escave) "
			"and 1 or 0 end; "
			"function quest_bounty(kind, abort, task, high) "
			"local p = vangers.universe.quests.plan_passenger_bounty("
			"kind, abort, task, high) quest_delivered = p.delivered and 1 or 0 "
			"quest_value = p.credits end; "
			"function quest_harvest_finish(result, game, pipetka, kernoboo) "
			"quest_flag = vangers.universe.quests.should_apply_harvest_finish("
			"result, game, pipetka, kernoboo) and 1 or 0 end; "
			"function quest_treasure_item(rubox) quest_action = "
			"vangers.universe.quests.plan_treasure_import_item(rubox) end; "
			"function quest_treasure_finalize(treasure, item, stolen) "
			"local p = vangers.universe.quests.plan_treasure_import_finalize("
			"treasure, item, stolen) quest_flag = p.clear_import and 1 or 0 "
			"quest_penalty = p.stolen_penalty and 1 or 0 "
			"quest_reset = p.reset_to_gamer and 1 or 0 end; "
			"function quest_race_penalty(destroyed, get, eleech, luck) "
			"local p = vangers.universe.quests.race_end_penalty("
			"destroyed, get, eleech, luck) quest_flag = p.apply and 1 or 0 "
			"quest_luck = p.luck quest_value = p.luck_message "
			"quest_all = p.count_all and 1 or 0 "
			"quest_sucks = p.count_sucks and 1 or 0 "
			"quest_dead_e = p.dead_eleech and 1 or 0 "
			"quest_dead_w = p.dead_weezyk and 1 or 0 end; "
			"function quest_harvest_flyfarmer(obj, fly) quest_flag = "
			"vangers.universe.quests.harvest_end_removes_fly_farmer("
			"obj, fly) and 1 or 0 end; "
			"function quest_harvest_farmer(ai, farmer) quest_flag = "
			"vangers.universe.quests.harvest_end_resets_farmer("
			"ai, farmer) and 1 or 0 end",
			"erase wrapper",
			&error
		),
		"define erase wrapper",
		error
	);

	const char *targets[] = {
		"passage", "race", "vangers", "escave", "spot", "dolly", "vanger",
		"item", "fly_farmer", "sheild", "swamp", "whirlpool", "beeb", "grib",
		"hive", "crypt", "raffa", "none",
	};
	const core::TabutaskEraseTarget core_targets[] = {
		core::TabutaskEraseTarget::Passage,
		core::TabutaskEraseTarget::Race,
		core::TabutaskEraseTarget::Vangers,
		core::TabutaskEraseTarget::Escave,
		core::TabutaskEraseTarget::Spot,
		core::TabutaskEraseTarget::Dolly,
		core::TabutaskEraseTarget::Vanger,
		core::TabutaskEraseTarget::Item,
		core::TabutaskEraseTarget::FlyFarmer,
		core::TabutaskEraseTarget::Sheild,
		core::TabutaskEraseTarget::Swamp,
		core::TabutaskEraseTarget::Whirlpool,
		core::TabutaskEraseTarget::Beeb,
		core::TabutaskEraseTarget::Grib,
		core::TabutaskEraseTarget::Hive,
		core::TabutaskEraseTarget::Crypt,
		core::TabutaskEraseTarget::Raffa,
		core::TabutaskEraseTarget::None,
	};
	const char *works[] = {
		"go_out", "kill", "defense", "deliver", "deliver_one", "deliver_or",
		"end_cycle_in_water", "change_cycle", "none",
	};
	const core::TabutaskEraseWork core_works[] = {
		core::TabutaskEraseWork::GoOut,
		core::TabutaskEraseWork::Kill,
		core::TabutaskEraseWork::Defense,
		core::TabutaskEraseWork::Deliver,
		core::TabutaskEraseWork::DeliverOne,
		core::TabutaskEraseWork::DeliverOr,
		core::TabutaskEraseWork::EndCycleInWater,
		core::TabutaskEraseWork::ChangeCycle,
		core::TabutaskEraseWork::None,
	};
	const auto resolution_name = [](core::TabutaskResolution resolution) {
		switch (resolution) {
		case core::TabutaskResolution::None:
			return "none";
		case core::TabutaskResolution::Bad:
			return "bad";
		case core::TabutaskResolution::Good:
			return "good";
		}
		return "?";
	};
	for (int active = 0; active < 2; ++active) {
		for (std::size_t t = 0; t < std::size(targets); ++t) {
			for (std::size_t w = 0; w < std::size(works); ++w) {
				const core::TabutaskErasePlan expected = core::PlanTabutaskErase(
					active != 0,
					core_targets[t],
					core_works[w]
				);
				const std::string call = "quest_erase(" +
					std::string(active ? "true" : "false") + ", '" +
					targets[t] + "', '" + works[w] + "')";
				if (!engine.LoadString(call, "quest erase", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual_active = 0;
				double demote = 0;
				double resolution_ok = 0;
				if (!Eval(engine, "quest_active", &actual_active, &error) ||
					!Eval(engine, "quest_demote", &demote, &error) ||
					!Eval(
						engine,
						"(quest_resolution == '" +
							std::string(resolution_name(expected.resolution)) +
							"' and 1 or 0)",
						&resolution_ok,
						&error
					)) {
					continue;
				}
				Check(
					(actual_active != 0.0) == expected.active &&
						resolution_ok == 1.0 &&
						(demote != 0.0) == expected.demote_target,
					"tabutask erase shadow " + call
				);
			}
		}
	}

	for (int param1 : {-1, 0, 1, 5}) {
		for (int cycle : {0, 2}) {
			for (int active = 0; active < 2; ++active) {
				for (std::size_t t = 0; t < std::size(targets); ++t) {
					for (std::size_t w = 0; w < std::size(works); ++w) {
						for (int water = 0; water < 2; ++water) {
							const core::TabutaskCyclePlan expected =
								core::PlanTabutaskCycle(
									param1,
									cycle,
									active != 0,
									core_targets[t],
									core_works[w],
									water != 0
								);
							const std::string call = "quest_cycle(" +
								std::to_string(param1) + ", " +
								std::to_string(cycle) + ", " +
								std::string(active ? "true" : "false") + ", '" +
								targets[t] + "', '" + works[w] + "', " +
								std::string(water ? "true" : "false") + ")";
							if (!engine.LoadString(call, "quest cycle", &error)) {
								continue;
							}
							double triggers = 0;
							double demote = 0;
							double resolution_ok = 0;
							if (!Eval(engine, "quest_triggers", &triggers, &error) ||
								!Eval(engine, "quest_demote", &demote, &error) ||
								!Eval(
									engine,
									"(quest_resolution == '" +
										std::string(resolution_name(expected.resolution)) +
										"' and 1 or 0)",
									&resolution_ok,
									&error
								)) {
								continue;
							}
							Check(
								(triggers != 0.0) == expected.triggers &&
									resolution_ok == 1.0 &&
									(demote != 0.0) == expected.demote_target,
								"tabutask cycle shadow " + call
							);
						}
					}
				}
			}
		}
	}

	const auto activation_target_name = [](core::TabutaskActivationTarget target) {
		switch (target) {
		case core::TabutaskActivationTarget::None:
			return "none";
		case core::TabutaskActivationTarget::FirstSpot:
			return "first_spot";
		case core::TabutaskActivationTarget::FirstEscave:
			return "first_escave";
		case core::TabutaskActivationTarget::CurrentTown:
			return "current_town";
		}
		return "?";
	};
	const auto activation_position_name =
		[](core::TabutaskActivationPosition position) {
			switch (position) {
			case core::TabutaskActivationPosition::None:
				return "none";
			case core::TabutaskActivationPosition::CurrentTown:
				return "current_town";
			case core::TabutaskActivationPosition::FirstPassage:
				return "first_passage";
			}
			return "?";
		};
	for (std::size_t w = 0; w < std::size(works); ++w) {
		for (int in_escave = 0; in_escave < 2; ++in_escave) {
			const core::TabutaskActivationPlan expected =
				core::PlanTabutaskActivation(core_works[w], in_escave != 0);
			const std::string call = "quest_activation('" + std::string(works[w]) +
				"', " + std::string(in_escave ? "true" : "false") + ")";
			if (!engine.LoadString(call, "quest activation", &error)) {
				continue;
			}
			double go_new = 0;
			double inventory = 0;
			double free_movement = 0;
			double target_ok = 0;
			double position_ok = 0;
			if (!Eval(engine, "quest_go_new", &go_new, &error) ||
				!Eval(engine, "quest_inventory", &inventory, &error) ||
				!Eval(engine, "quest_free", &free_movement, &error) ||
				!Eval(
					engine,
					"(quest_target == '" +
						std::string(activation_target_name(expected.target)) +
						"' and 1 or 0)",
					&target_ok,
					&error
				) ||
				!Eval(
					engine,
					"(quest_position == '" +
						std::string(activation_position_name(expected.position)) +
						"' and 1 or 0)",
					&position_ok,
					&error
				)) {
				continue;
			}
			Check(
				(go_new != 0.0) == expected.go_new_escave &&
					(inventory != 0.0) == expected.add_inventory &&
					(free_movement != 0.0) == expected.free_movement &&
					target_ok == 1.0 && position_ok == 1.0,
				"tabutask activation shadow " + call
			);
		}
	}

	for (int is_task = 0; is_task < 2; ++is_task) {
		for (int high = 0; high < 2; ++high) {
			for (int status = 0; status < 2; ++status) {
				const core::TabutaskItemScan expected = core::PlanTabutaskItemScan(
					is_task != 0,
					high != 0,
					status != 0
				);
				const std::string call = "quest_tabutask_item(" +
					std::string(is_task ? "true" : "false") + ", " +
					std::string(high ? "true" : "false") + ", " +
					std::string(status ? "true" : "false") + ")";
				if (!engine.LoadString(call, "quest tabutask item", &error)) {
					continue;
				}
				double activate = 0;
				double pending = 0;
				if (!Eval(engine, "quest_activate", &activate, &error) ||
					!Eval(engine, "quest_pending", &pending, &error)) {
					continue;
				}
				Check(
					(activate != 0.0) == expected.activate &&
						(pending != 0.0) == expected.pending,
					"tabutask item shadow " + call
				);
			}
		}
	}

	for (int param : {-1, 0, 1, 2, 3, 65535}) {
		const int expected = core::GoodPriceCoefficient(param);
		const std::string call = "quest_good_coef(" + std::to_string(param) + ")";
		if (engine.LoadString(call, "quest good coef", &error)) {
			double actual = 0;
			if (Eval(engine, "quest_value", &actual, &error)) {
				Check(actual == expected, "good coefficient shadow " + call);
			}
		}
	}

	for (int id : {-1, 0, 3, 5, 10}) {
		for (int task_id : {0, 3}) {
			for (int count : {0, 2, 5}) {
				for (int atype : {0, 1}) {
					for (int good : {0, 1}) {
						const bool expected = core::TabutaskCashEligible(
							id,
							task_id,
							count,
							atype,
							good
						);
						const std::string call = "quest_cash(" + std::to_string(id) +
							", " + std::to_string(task_id) + ", " +
							std::to_string(count) + ", " + std::to_string(atype) + ", " +
							std::to_string(good) + ")";
						if (engine.LoadString(call, "quest cash", &error)) {
							double actual = 0;
							if (Eval(engine, "quest_flag", &actual, &error)) {
								Check(
									(actual != 0.0) == expected,
									"tabutask cash shadow " + call
								);
							}
						}
					}
				}
			}
		}
	}

	for (int item : {-1, 0, 5}) {
		for (int goods : {-1, 0, 5}) {
			const bool expected = core::RaceEndClearsStartItem(item, goods);
			const std::string call = "quest_clear_start(" + std::to_string(item) +
				", " + std::to_string(goods) + ")";
			if (engine.LoadString(call, "quest clear start", &error)) {
				double actual = 0;
				if (Eval(engine, "quest_flag", &actual, &error)) {
					Check((actual != 0.0) == expected, "race end clear shadow " + call);
				}
			}
		}
	}

	for (int treasure : {-1, 0, 5}) {
		for (int escave : {-1, 0, 5}) {
			const bool expected = core::ArrestTreasureToShop(treasure, escave);
			const std::string call = "quest_arrest_treasure(" +
				std::to_string(treasure) + ", " + std::to_string(escave) + ")";
			if (engine.LoadString(call, "quest arrest treasure", &error)) {
				double actual = 0;
				if (Eval(engine, "quest_flag", &actual, &error)) {
					Check((actual != 0.0) == expected, "arrest treasure shadow " + call);
				}
			}
		}
	}

	for (int rubox = 0; rubox < 2; ++rubox) {
		const core::TreasureImportItemAction expected =
			core::PlanTreasureImportItem(rubox != 0);
		const std::string call =
			"quest_treasure_item(" + std::string(rubox ? "true" : "false") + ")";
		if (!engine.LoadString(call, "quest treasure item", &error)) {
			continue;
		}
		const char *expected_name =
			expected == core::TreasureImportItemAction::RemoveRubox
			? "remove_rubox"
			: "keep";
		Check(
			NumberIs(
				engine,
				"(quest_action == '" + std::string(expected_name) + "' and 1 or 0)",
				1.0
			),
			"treasure import item shadow " + call
		);
	}

	for (int has_treasure = 0; has_treasure < 2; ++has_treasure) {
		for (int has_item = 0; has_item < 2; ++has_item) {
			for (int stolen = 0; stolen < 2; ++stolen) {
				const core::TreasureImportFinalizePlan expected =
					core::PlanTreasureImportFinalize(
						has_treasure != 0,
						has_item != 0,
						stolen != 0
					);
				const std::string call = "quest_treasure_finalize(" +
					std::string(has_treasure ? "true" : "false") + ", " +
					std::string(has_item ? "true" : "false") + ", " +
					std::string(stolen ? "true" : "false") + ")";
				if (!engine.LoadString(call, "quest treasure finalize", &error)) {
					continue;
				}
				double clear = 0;
				double penalty = 0;
				double reset = 0;
				if (!Eval(engine, "quest_flag", &clear, &error) ||
					!Eval(engine, "quest_penalty", &penalty, &error) ||
					!Eval(engine, "quest_reset", &reset, &error)) {
					continue;
				}
				Check(
					(clear != 0.0) == expected.clear_import &&
						(penalty != 0.0) == expected.stolen_penalty &&
						(reset != 0.0) == expected.reset_to_gamer,
					"treasure import finalize shadow " + call
				);
			}
		}
	}

	for (int destroyed = 0; destroyed < 2; ++destroyed) {
		for (int get_eleech = 0; get_eleech < 2; ++get_eleech) {
			for (int eleech = 0; eleech < 2; ++eleech) {
				for (int luck : {0, 5, 15}) {
					const core::RaceEndPenaltyPlan expected =
						core::PlanRaceEndPenalty(
							destroyed != 0,
							get_eleech != 0,
							eleech != 0,
							luck
						);
					const std::string call = "quest_race_penalty(" +
						std::string(destroyed ? "true" : "false") + ", " +
						std::string(get_eleech ? "true" : "false") + ", " +
						std::string(eleech ? "true" : "false") + ", " +
						std::to_string(luck) + ")";
					if (!engine.LoadString(call, "quest race penalty", &error)) {
						continue;
					}
					double apply = 0;
					double actual_luck = 0;
					double message = 0;
					double all = 0;
					double sucks = 0;
					double dead_e = 0;
					double dead_w = 0;
					if (!Eval(engine, "quest_flag", &apply, &error) ||
						!Eval(engine, "quest_luck", &actual_luck, &error) ||
						!Eval(engine, "quest_value", &message, &error) ||
						!Eval(engine, "quest_all", &all, &error) ||
						!Eval(engine, "quest_sucks", &sucks, &error) ||
						!Eval(engine, "quest_dead_e", &dead_e, &error) ||
						!Eval(engine, "quest_dead_w", &dead_w, &error)) {
						continue;
					}
					Check(
						(apply != 0.0) == expected.apply &&
							actual_luck == expected.luck &&
							message == expected.luck_message &&
							(all != 0.0) == expected.count_all &&
							(sucks != 0.0) == expected.count_sucks &&
							(dead_e != 0.0) == expected.dead_eleech &&
							(dead_w != 0.0) == expected.dead_weezyk,
						"race end penalty shadow " + call
					);
				}
			}
		}
	}

	const char *bounty_kinds[] = {"none", "eleepod", "beeboorat", "zeex"};
	const core::PassengerBountyKind core_bounties[] = {
		core::PassengerBountyKind::None,
		core::PassengerBountyKind::Eleepod,
		core::PassengerBountyKind::Beeboorat,
		core::PassengerBountyKind::Zeex,
	};
	for (int k = 0; k < 4; ++k) {
		for (int abort = 0; abort < 2; ++abort) {
			for (int task : {1, 5}) {
				for (int high : {1, 5}) {
					const core::PassengerBountyPlan expected =
						core::PlanPassengerBounty(
							core_bounties[k],
							abort != 0,
							task,
							high
						);
					const std::string call = "quest_bounty('" +
						std::string(bounty_kinds[k]) + "', " +
						std::string(abort ? "true" : "false") + ", " +
						std::to_string(task) + ", " + std::to_string(high) + ")";
					if (!engine.LoadString(call, "quest bounty", &error)) {
						continue;
					}
					double delivered = 0;
					double credits = 0;
					if (!Eval(engine, "quest_delivered", &delivered, &error) ||
						!Eval(engine, "quest_value", &credits, &error)) {
						continue;
					}
					Check(
						(delivered != 0.0) == expected.delivered &&
							credits == expected.credits,
						"passenger bounty shadow " + call
					);
				}
			}
		}
	}

	for (int result : {-1, 0, 1}) {
		for (int game : {-1, 0, 1}) {
			for (int pipetka = 0; pipetka < 2; ++pipetka) {
				for (int kernoboo = 0; kernoboo < 2; ++kernoboo) {
					const bool expected = core::ShouldApplyHarvestFinish(
						result,
						game,
						pipetka != 0,
						kernoboo != 0
					);
					const std::string call = "quest_harvest_finish(" +
						std::to_string(result) + ", " + std::to_string(game) + ", " +
						std::string(pipetka ? "true" : "false") + ", " +
						std::string(kernoboo ? "true" : "false") + ")";
					if (engine.LoadString(call, "quest harvest finish", &error)) {
						double actual = 0;
						if (Eval(engine, "quest_flag", &actual, &error)) {
							Check(
								(actual != 0.0) == expected,
								"harvest finish shadow " + call
							);
						}
					}
				}
			}
		}
	}

	for (int object_type : {-1, 0, 5}) {
		for (int fly_type : {-1, 0, 5}) {
			const bool expected =
				core::HarvestEndRemovesFlyFarmer(object_type, fly_type);
			const std::string call = "quest_harvest_flyfarmer(" +
				std::to_string(object_type) + ", " + std::to_string(fly_type) + ")";
			if (engine.LoadString(call, "quest harvest flyfarmer", &error)) {
				double actual = 0;
				if (Eval(engine, "quest_flag", &actual, &error)) {
					Check(
						(actual != 0.0) == expected,
						"harvest fly farmer shadow " + call
					);
				}
			}
		}
	}

	for (int ai_action : {-1, 0, 5}) {
		for (int farmer_action : {-1, 0, 5}) {
			const bool expected =
				core::HarvestEndResetsFarmer(ai_action, farmer_action);
			const std::string call = "quest_harvest_farmer(" +
				std::to_string(ai_action) + ", " +
				std::to_string(farmer_action) + ")";
			if (engine.LoadString(call, "quest harvest farmer", &error)) {
				double actual = 0;
				if (Eval(engine, "quest_flag", &actual, &error)) {
					Check(
						(actual != 0.0) == expected,
						"harvest farmer reset shadow " + call
					);
				}
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
