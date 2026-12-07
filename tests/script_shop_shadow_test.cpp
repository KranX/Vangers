#include "core/mech_trade.h"
#include "core/shop_rules.h"
#include "core/trade_rules.h"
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

std::string Integer(int value) {
	return std::to_string(value);
}

std::string Boolean(bool value) {
	return value ? "true" : "false";
}

long long PlanHash(const std::vector<vangers::core::ShopStockEntry> &plan) {
	constexpr long long kMod = 1000000007;
	long long hash = static_cast<long long>(plan.size());
	for (const vangers::core::ShopStockEntry &entry : plan) {
		hash = (hash * 131 + entry.type) % kMod;
		hash = (hash * 131 + entry.param1) % kMod;
		hash = (hash * 131 + entry.param2) % kMod;
	}
	return hash;
}

std::string PlanHashExpression(const std::string &requests) {
	return "(function() local requests = " + requests +
		" local plan = vangers.universe.shop.build_stock_plan(requests, %WORLD%, "
		"%MAX%, %ID%) local h = #plan for i = 1, #plan do h = (h * 131 + "
		"plan[i].type) % 1000000007 h = (h * 131 + plan[i].param1) % 1000000007 "
		"h = (h * 131 + plan[i].param2) % 1000000007 end return h end)()";
}

std::string ReplaceToken(
	std::string text,
	const std::string &token,
	const std::string &value
) {
	const std::size_t position = text.find(token);
	if (position != std::string::npos) {
		text.replace(position, token.size(), value);
	}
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
		engine.LoadFile(std::string(TEST_SCRIPTS_DIR) + "/universe/shop.lua", &error),
		"load shop rules",
		error
	);

	Check(
		engine.LoadString(
			"function shop_price(base_buy, base_sell, status, param2, terminator, "
			"dead_world, network, cq, mq, coefficient, dominance, add_dominance) "
			"local p = vangers.universe.shop.item_price({"
			"base_buy=base_buy, base_sell=base_sell, status=status, param2=param2, "
			"terminator=terminator, dead_world=dead_world, network=network, cq=cq, "
			"mq=mq, goods_coefficient=coefficient, dominance=dominance, "
			"add_dominance=add_dominance}) shop_buy = p.buy shop_sell = p.sell end",
			"shop price wrapper",
			&error
		),
		"define shop price wrapper",
		error
	);

	Check(
		engine.LoadString(
			"function shop_weapon(missing, item_here, roll3) shop_flag = "
			"vangers.universe.shop.weapon_restock(missing, item_here, roll3) "
			"and 1 or 0 end "
			"function shop_ammo(roll10) shop_count = "
			"vangers.universe.shop.ammo_restock_count(roll10) end; "
			"function shop_passenger_target(world) shop_target_kind = "
			"vangers.universe.shop.passenger_target_kind_for_world(world) end; "
			"function shop_passenger_escave(world_id, second_roll) shop_flag = "
			"vangers.universe.shop.passenger_target_prefers_escave("
			"world_id, second_roll) and 1 or 0 end; "
			"function shop_constructor(mech_type, first) local p = "
			"vangers.universe.shop.decode_mechos_constructor(mech_type, first) "
			"shop_type = p.type shop_constructor_value = p.constructor "
			"shop_is_constructor = p.is_constructor and 1 or 0 end; "
			"function shop_import(goods, conlarver, dead_world, passenger) "
			"local p = vangers.universe.shop.plan_import("
			"goods, conlarver, dead_world, passenger) "
			"shop_create_item = p.create_item and 1 or 0 "
			"shop_copy_params = p.copy_params and 1 or 0 "
			"shop_reset_wait = p.reset_passenger_wait and 1 or 0 end; "
			"function shop_encode_mech(type, first, constructor, price) "
			"local p = vangers.universe.shop.encode_mechos_constructor("
			"type, first, constructor, price) shop_type = p.type shop_price = p.price end; "
			"function shop_clamp_mech(buy, sell, dead) "
			"local p = vangers.universe.shop.clamp_mech_trade_price(buy, sell, dead) "
			"shop_buy = p.buy shop_sell = p.sell end; "
			"function shop_export_coef(sell, coef) shop_sell = "
			"vangers.universe.shop.apply_export_trade_coefficient(sell, coef) end; "
			"function shop_device_export(buy, sell, param2, def, term, net, cq, mq) "
			"local p = vangers.universe.shop.adjust_device_export_price("
			"buy, sell, param2, def, term, net, cq, mq) "
			"shop_buy = p.buy shop_sell = p.sell end; "
			"function shop_ammo_export(buy, sell, param2, net, cq, mq) "
			"local p = vangers.universe.shop.adjust_ammo_export_price("
			"buy, sell, param2, net, cq, mq) shop_buy = p.buy shop_sell = p.sell end; "
			"function shop_export_dom(buy, sell, dom) "
			"local p = vangers.universe.shop.adjust_export_dominance(buy, sell, dom) "
			"shop_buy = p.buy shop_sell = p.sell end; "
			"function shop_export_final(buy, sell, rotten, dead) "
			"local p = vangers.universe.shop.finalize_export_price("
			"buy, sell, rotten, dead) shop_buy = p.buy shop_sell = p.sell end",
			"shop restock wrapper",
			&error
		),
		"define shop restock wrapper",
		error
	);

	for (int base_buy : {10, 100}) {
		for (int base_sell : {5, 50}) {
			for (int status = 0; status <= 8; ++status) {
				for (int param2 : {1, 2}) {
					for (bool terminator : {false, true}) {
						for (bool dead_world : {false, true}) {
							for (bool network : {false, true}) {
								for (int coefficient : {0, 10}) {
									for (int dominance : {-150, 50}) {
										core::ShopItemPriceInput input;
										input.base_buy = base_buy;
										input.base_sell = base_sell;
										input.status = status;
										input.param2 = param2;
										input.terminator = terminator;
										input.dead_world = dead_world;
										input.network = network;
										input.cq = 2;
										input.mq = 2;
										input.goods_coefficient = coefficient;
										input.dominance = dominance;
										input.add_dominance = 0;
										const core::ShopItemPrice expected =
											core::ComputeShopItemPrice(input);
										const std::string call = "shop_price(" +
											Integer(base_buy) + ", " + Integer(base_sell) +
											", " + Integer(status) + ", " +
											Integer(param2) + ", " + Boolean(terminator) +
											", " + Boolean(dead_world) + ", " +
											Boolean(network) + ", 2, 2, " +
											Integer(coefficient) + ", " +
											Integer(dominance) + ", 0)";
										if (!engine.LoadString(call, "shop price", &error)) {
											Check(false, "call " + call, error);
											continue;
										}
										double actual_buy = 0;
										double actual_sell = 0;
										std::string eval_error;
										if (!engine.EvaluateNumber(
												"shop_buy",
												&actual_buy,
												&eval_error
											) ||
											!engine.EvaluateNumber(
												"shop_sell",
												&actual_sell,
												&eval_error
											)) {
											Check(false, "evaluate " + call, eval_error);
											continue;
										}
										Check(
											actual_buy == expected.buy &&
												actual_sell == expected.sell,
											"shop item price " + call,
											std::to_string(actual_buy) + "/" +
												std::to_string(actual_sell) + " != " +
												std::to_string(expected.buy) + "/" +
												std::to_string(expected.sell)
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

	for (int random_offset = -1; random_offset <= 10; ++random_offset) {
		Check(
			NumberIs(
				engine,
				"vangers.universe.shop.stock_quantity(" +
					std::to_string(random_offset) + ")",
				core::StockQuantity(random_offset)
			),
			"stock quantity shadow " + std::to_string(random_offset)
		);
	}

	for (int maximum = -2; maximum <= 10; ++maximum) {
		Check(
			NumberIs(
				engine,
				"vangers.universe.shop.poponka_quantity(" + std::to_string(maximum) +
					")",
				core::PoponkaQuantity(maximum)
			),
			"poponka quantity shadow " + std::to_string(maximum)
		);
	}

	const int worlds[] = {-1, 0, 1, 2, 3};
	const int totals[] = {-2, 0, 2, 5};
	const bool flags[] = {false, true};
	for (int world : worlds) {
		for (int first : totals) {
			for (int second : totals) {
				int nymbos = 0;
				int phlegma = 0;
				int heroin = 0;
				int shrub = 0;
				int poponka = 0;
				int toxick = 0;
				if (world == 0) {
					nymbos = first;
					phlegma = second;
				} else if (world == 1) {
					heroin = first;
					shrub = second;
				} else if (world == 2) {
					poponka = first;
					toxick = second;
				}
				for (bool all_items : flags) {
					for (bool network : flags) {
						const std::string expression =
							"vangers.universe.shop.may_tabu(" +
							Integer(world) + ", " + Integer(nymbos) + ", " +
							Integer(phlegma) + ", " + Integer(heroin) + ", " +
							Integer(shrub) + ", " + Integer(poponka) + ", " +
							Integer(toxick) + ", " + Boolean(all_items) + ", " +
							Boolean(network) + ") and 1 or 0";
						Check(
							NumberIs(
								engine,
								expression,
								core::MayOfferTabuTask(
									world,
									nymbos,
									phlegma,
									heroin,
									shrub,
									poponka,
									toxick,
									all_items,
									network
								)
									? 1
									: 0
							),
							"may tabu shadow " + expression
						);
					}
				}
			}
		}
	}

	const int task_ids[] = {-1, 0, 5};
	const int task_counts[] = {-1, 0, 1, 3};
	for (int task_id : task_ids) {
		for (int task_count : task_counts) {
			for (int roll = -2; roll <= task_count + 2; ++roll) {
				for (int mask = 0; mask < 256; ++mask) {
					auto available = [&](int index) {
						return index >= 0 && index < 8 && (mask & (1 << index)) != 0;
					};
					const int expected =
						core::FindTabuTask(task_id, task_count, roll, available);
					std::string table = "({";
					for (int index = 0; index < 8; ++index) {
						if ((mask & (1 << index)) != 0) {
							table += "[" + Integer(index) + "]=true,";
						}
					}
					table += "})";
					const std::string expression =
						"(vangers.universe.shop.find_tabu_task(" +
						Integer(task_id) + ", " + Integer(task_count) + ", " +
						Integer(roll) + ", function(i) return " + table +
						"[i] end) or -999)";
					Check(
						NumberIs(engine, expression, expected < 0 ? -999 : expected),
						"find tabu task shadow " + Integer(task_id) + "/" +
							Integer(task_count) + "/" + Integer(roll) + "/" +
							Integer(mask)
					);
				}
			}
		}
	}

	for (bool all_items : flags) {
		for (int tabu_good = -1; tabu_good <= 2; ++tabu_good) {
			for (bool passenger_wait : flags) {
				const std::string expression =
					"vangers.universe.shop.may_passenger(" +
					Boolean(all_items) + ", " + Integer(tabu_good) + ", " +
					Boolean(passenger_wait) + ") and 1 or 0";
				Check(
					NumberIs(
						engine,
						expression,
						core::MayOfferPassenger(all_items, tabu_good, passenger_wait)
							? 1
							: 0
					),
					"may passenger shadow " + expression
				);
			}
		}
	}

	for (int world = -2; world <= 4; ++world) {
		Check(
			NumberIs(
				engine,
				"vangers.universe.shop.passenger_item_for_world(" + Integer(world) +
					")",
				core::PassengerItemForWorld(world)
			),
			"passenger world item shadow " + Integer(world)
		);
	}

	const int plan_types[] = {0, 1, 2};
	const int plan_counts[] = {-1, 0, 1, 2, 4};
	const int plan_worlds[] = {0, 1, 2};
	const int plan_maxima[] = {-1, 0, 4, 8};
	const int plan_ids[] = {-1, 0, 2};
	for (int type : plan_types) {
		for (int count : plan_counts) {
			for (bool poponka : flags) {
				for (int world : plan_worlds) {
					for (int maximum : plan_maxima) {
						for (int id : plan_ids) {
							const std::vector<core::ShopStockRequest> requests = {
								core::ShopStockRequest{type, count, poponka},
							};
							const auto expected = core::BuildShopStockPlan(
								requests,
								world,
								maximum,
								id
							);
							std::string expression = PlanHashExpression(
								std::string("{{type=") + Integer(type) + ",count=" +
								Integer(count) + ",poponka=" + Boolean(poponka) + "}}"
							);
							expression = ReplaceToken(
								expression,
								"%WORLD%",
								Integer(world)
							);
							expression = ReplaceToken(
								expression,
								"%MAX%",
								Integer(maximum)
							);
							expression = ReplaceToken(expression, "%ID%", Integer(id));
							Check(
								NumberIs(
									engine,
									expression,
									static_cast<double>(PlanHash(expected))
								),
								"shop stock plan shadow " + Integer(type) + "/" +
									Integer(count) + "/" + Boolean(poponka) + "/" +
									Integer(world) + "/" + Integer(maximum) + "/" +
									Integer(id)
							);
						}
					}
				}
			}
		}
	}

	const std::vector<core::ShopStockRequest> mixed_requests = {
		core::ShopStockRequest{10, 2, false},
		core::ShopStockRequest{20, 3, true},
		core::ShopStockRequest{30, 1, false},
	};
	const auto mixed_expected = core::BuildShopStockPlan(mixed_requests, 2, 6, 3);
	std::string mixed_expression = PlanHashExpression(
		"{{type=10,count=2,poponka=false},{type=20,count=3,poponka=true},"
		"{type=30,count=1,poponka=false}}"
	);
	mixed_expression = ReplaceToken(mixed_expression, "%WORLD%", "2");
	mixed_expression = ReplaceToken(mixed_expression, "%MAX%", "6");
	mixed_expression = ReplaceToken(mixed_expression, "%ID%", "3");
	Check(
		NumberIs(engine, mixed_expression, static_cast<double>(PlanHash(mixed_expected))),
		"mixed shop stock plan shadow"
	);

	const int maxima[] = {0, 1, 2, 4, 10};
	for (int maximum : maxima) {
		for (int index = -2; index <= maximum + 2; ++index) {
			for (int skip = -2; skip <= maximum + 2; ++skip) {
				const std::string expression =
					"vangers.universe.shop.next_poponka_index(" +
					std::to_string(index) + ", " + std::to_string(skip) + ", " +
					std::to_string(maximum) + ")";
				const int expected = core::NextPoponkaIndex(index, skip, maximum);
				Check(
					NumberIs(engine, expression, expected),
					"poponka index shadow " + std::to_string(index) + "/" +
						std::to_string(skip) + "/" + std::to_string(maximum)
				);
			}
		}
	}

	for (int mask = 0; mask < 8; ++mask) {
		const bool missing = (mask & 1) != 0;
		const bool item_here = (mask & 2) != 0;
		const bool roll3 = (mask & 4) != 0;
		const bool expected = core::ShopWeaponRestock(missing, item_here, roll3);
		const std::string call = "shop_weapon(" + std::string(missing ? "true" : "false") +
			", " + (item_here ? "true" : "false") + ", " +
			(roll3 ? "true" : "false") + ")";
		if (!engine.LoadString(call, "shop weapon", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!engine.EvaluateNumber("shop_flag", &actual, &error)) {
			Check(false, "evaluate " + call, error);
			continue;
		}
		Check((actual != 0.0) == expected, "shop weapon shadow " + call);
	}

	for (int roll10 = -2; roll10 <= 12; ++roll10) {
		const int expected = core::ShopAmmoRestockCount(roll10);
		const std::string call = "shop_ammo(" + std::to_string(roll10) + ")";
		if (!engine.LoadString(call, "shop ammo", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!engine.EvaluateNumber("shop_count", &actual, &error)) {
			Check(false, "evaluate " + call, error);
			continue;
		}
		Check(
			actual == static_cast<double>(expected),
			"shop ammo shadow " + call,
			std::to_string(actual) + " != " + std::to_string(expected)
		);
	}

	const auto target_name = [](core::PassengerTargetKind kind) {
		switch (kind) {
		case core::PassengerTargetKind::None:
			return "none";
		case core::PassengerTargetKind::FirstSpot:
			return "first_spot";
		case core::PassengerTargetKind::RandomSpot:
			return "random_spot";
		case core::PassengerTargetKind::EscaveOrSpot:
			return "escave_or_spot";
		}
		return "?";
	};
	for (int world = -1; world <= 3; ++world) {
		const core::PassengerTargetKind expected =
			core::PassengerTargetKindForWorld(world);
		const std::string call =
			"shop_passenger_target(" + std::to_string(world) + ")";
		if (engine.LoadString(call, "shop passenger target", &error)) {
			double ok = 0;
			if (Eval(
					engine,
					"(shop_target_kind == '" + std::string(target_name(expected)) +
						"' and 1 or 0)",
					&ok,
					&error
				)) {
				Check(ok == 1.0, "passenger target shadow " + call);
			}
		}
	}

	for (int world_id = 0; world_id <= 3; ++world_id) {
		for (int second = 0; second < 2; ++second) {
			const bool expected =
				core::PassengerTargetPrefersEscave(world_id, second != 0);
			const std::string call = "shop_passenger_escave(" +
				std::to_string(world_id) + ", " +
				std::string(second ? "true" : "false") + ")";
			if (engine.LoadString(call, "shop passenger escave", &error)) {
				double actual = 0;
				if (Eval(engine, "shop_flag", &actual, &error)) {
					Check((actual != 0.0) == expected, "passenger escave shadow " + call);
				}
			}
		}
	}

	for (int first : {0, 5, 10}) {
		for (int type = -1; type <= first + 12; ++type) {
			const core::MechosConstructorDecode expected =
				core::DecodeMechosConstructor(type, first);
			const std::string call = "shop_constructor(" + std::to_string(type) +
				", " + std::to_string(first) + ")";
			if (!engine.LoadString(call, "shop constructor", &error)) {
				continue;
			}
			double actual_type = 0;
			double constructor = 0;
			double is_constructor = 0;
			if (!Eval(engine, "shop_type", &actual_type, &error) ||
				!Eval(engine, "shop_constructor_value", &constructor, &error) ||
				!Eval(engine, "shop_is_constructor", &is_constructor, &error)) {
				continue;
			}
			Check(
				actual_type == expected.type &&
					constructor == expected.constructor &&
					(is_constructor != 0.0) == expected.is_constructor,
				"constructor decode shadow " + call
			);
		}
	}

	for (int goods = 0; goods < 2; ++goods) {
		for (int conlarver = 0; conlarver < 2; ++conlarver) {
			for (int dead = 0; dead < 2; ++dead) {
				for (int passenger = 0; passenger < 2; ++passenger) {
					const core::ShopImportDecision expected = core::PlanShopImport(
						goods != 0,
						conlarver != 0,
						dead != 0,
						passenger != 0
					);
					const std::string call = "shop_import(" +
						std::string(goods ? "true" : "false") + ", " +
						std::string(conlarver ? "true" : "false") + ", " +
						std::string(dead ? "true" : "false") + ", " +
						std::string(passenger ? "true" : "false") + ")";
					if (!engine.LoadString(call, "shop import", &error)) {
						continue;
					}
					double create = 0;
					double copy = 0;
					double reset = 0;
					if (!Eval(engine, "shop_create_item", &create, &error) ||
						!Eval(engine, "shop_copy_params", &copy, &error) ||
						!Eval(engine, "shop_reset_wait", &reset, &error)) {
						continue;
					}
					Check(
						(create != 0.0) == expected.create_item &&
							(copy != 0.0) == expected.copy_params &&
							(reset != 0.0) == expected.reset_passenger_wait,
						"shop import shadow " + call
					);
				}
			}
		}
	}

	for (int type : {-1, 0, 5, 10, 15}) {
		for (int first : {0, 5, 10}) {
			for (int constructor : {0, 1, 3}) {
				for (int price : {0, 1, 100}) {
					const core::MechConstructorEncode expected =
						core::EncodeMechosConstructor(type, first, constructor, price);
					const std::string call = "shop_encode_mech(" +
						std::to_string(type) + ", " + std::to_string(first) + ", " +
						std::to_string(constructor) + ", " + std::to_string(price) +
						")";
					if (!engine.LoadString(call, "shop encode mech", &error)) {
						continue;
					}
					double actual_type = 0;
					double actual_price = 0;
					if (!Eval(engine, "shop_type", &actual_type, &error) ||
						!Eval(engine, "shop_price", &actual_price, &error)) {
						continue;
					}
					Check(
						actual_type == expected.type && actual_price == expected.price,
						"mech constructor encode shadow " + call
					);
				}
			}
		}
	}

	for (int buy : {-1, 0, 5, 100}) {
		for (int sell : {-1, 0, 5, 200}) {
			for (int dead = 0; dead < 2; ++dead) {
				const core::MechTradePrice expected =
					core::ClampMechTradePrice(buy, sell, dead != 0);
				const std::string call = "shop_clamp_mech(" + std::to_string(buy) +
					", " + std::to_string(sell) + ", " +
					std::string(dead ? "true" : "false") + ")";
				if (!engine.LoadString(call, "shop clamp mech", &error)) {
					continue;
				}
				double actual_buy = 0;
				double actual_sell = 0;
				if (!Eval(engine, "shop_buy", &actual_buy, &error) ||
					!Eval(engine, "shop_sell", &actual_sell, &error)) {
					continue;
				}
				Check(
					actual_buy == expected.buy && actual_sell == expected.sell,
					"mech price clamp shadow " + call
				);
			}
		}
	}

	for (int sell : {-100, 0, 1, 100, 1000}) {
		for (int coef : {0, 1, 2, 3}) {
			const int expected = core::ApplyExportTradeCoefficient(sell, coef);
			const std::string call = "shop_export_coef(" + std::to_string(sell) +
				", " + std::to_string(coef) + ")";
			if (!engine.LoadString(call, "shop export coef", &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "shop_sell", &actual, &error)) {
				Check(actual == expected, "export coefficient shadow " + call);
			}
		}
	}

	for (int buy : {0, 5, 100}) {
		for (int sell : {0, 2, 50}) {
			for (int param2 : {0, 1, 5}) {
				for (int def : {0, 4}) {
					for (int term = 0; term < 2; ++term) {
						for (int net = 0; net < 2; ++net) {
							const core::ExportPrice expected =
								core::AdjustDeviceExportPrice(
									buy,
									sell,
									param2,
									def,
									term != 0,
									net != 0,
									2,
									5
								);
							const std::string call = "shop_device_export(" +
								std::to_string(buy) + ", " + std::to_string(sell) + ", " +
								std::to_string(param2) + ", " + std::to_string(def) + ", " +
								std::string(term ? "true" : "false") + ", " +
								std::string(net ? "true" : "false") + ", 2, 5)";
							if (!engine.LoadString(call, "shop device export", &error)) {
								continue;
							}
							double actual_buy = 0;
							double actual_sell = 0;
							if (Eval(engine, "shop_buy", &actual_buy, &error) &&
								Eval(engine, "shop_sell", &actual_sell, &error)) {
								Check(
									actual_buy == expected.buy &&
										actual_sell == expected.sell,
									"device export shadow " + call
								);
							}
						}
					}
				}
			}
		}
	}

	for (int buy : {0, 5}) {
		for (int sell : {0, 3}) {
			for (int param2 : {0, 2}) {
				for (int net = 0; net < 2; ++net) {
					const core::ExportPrice expected = core::AdjustAmmoExportPrice(
						buy,
						sell,
						param2,
						net != 0,
						2,
						5
					);
					const std::string call = "shop_ammo_export(" +
						std::to_string(buy) + ", " + std::to_string(sell) + ", " +
						std::to_string(param2) + ", " +
						std::string(net ? "true" : "false") + ", 2, 5)";
					if (!engine.LoadString(call, "shop ammo export", &error)) {
						continue;
					}
					double actual_buy = 0;
					double actual_sell = 0;
					if (Eval(engine, "shop_buy", &actual_buy, &error) &&
						Eval(engine, "shop_sell", &actual_sell, &error)) {
						Check(
							actual_buy == expected.buy && actual_sell == expected.sell,
							"ammo export shadow " + call
						);
					}
				}
			}
		}
	}

	for (int buy : {-10, 0, 100}) {
		for (int sell : {-10, 0, 50}) {
			for (int dominance : {-150, -50, 0, 50, 150}) {
				const core::ExportPrice expected =
					core::AdjustExportDominance(buy, sell, dominance);
				const std::string call = "shop_export_dom(" + std::to_string(buy) +
					", " + std::to_string(sell) + ", " +
					std::to_string(dominance) + ")";
				if (!engine.LoadString(call, "shop export dom", &error)) {
					continue;
				}
				double actual_buy = 0;
				double actual_sell = 0;
				if (Eval(engine, "shop_buy", &actual_buy, &error) &&
					Eval(engine, "shop_sell", &actual_sell, &error)) {
					Check(
						actual_buy == expected.buy && actual_sell == expected.sell,
						"export dominance shadow " + call
					);
				}
			}

			for (int rotten = 0; rotten < 2; ++rotten) {
				for (int dead = 0; dead < 2; ++dead) {
					const core::ExportPrice expected =
						core::FinalizeExportPrice(buy, sell, rotten != 0, dead != 0);
					const std::string call = "shop_export_final(" +
						std::to_string(buy) + ", " + std::to_string(sell) + ", " +
						std::string(rotten ? "true" : "false") + ", " +
						std::string(dead ? "true" : "false") + ")";
					if (!engine.LoadString(call, "shop export final", &error)) {
						continue;
					}
					double actual_buy = 0;
					double actual_sell = 0;
					if (Eval(engine, "shop_buy", &actual_buy, &error) &&
						Eval(engine, "shop_sell", &actual_sell, &error)) {
						Check(
							actual_buy == expected.buy && actual_sell == expected.sell,
							"export final shadow " + call
						);
					}
				}
			}
		}
	}

	Check(
		engine.LoadString(
			"function shop_random_poponka(rolls, skip) shop_value = "
			"vangers.universe.shop.select_random_poponka(rolls, skip) end; "
			"function shop_buy_counter(buy, count, quantity) shop_value = "
			"vangers.universe.shop.clamp_buy_counter(buy, count, quantity) end",
			"shop poponka wrapper",
			&error
		),
		"define shop poponka wrapper",
		error
	);

	const std::vector<std::vector<int>> roll_cases = {
		{5, 5, 5},
		{2, 2, 7},
		{0, 1, 2},
		{9, 9, 3},
		{1, 1, 0},
	};
	for (const auto &rolls : roll_cases) {
		for (int skip : {0, 2, 9}) {
			std::size_t cursor = 0;
			const int expected = core::SelectRandomPoponkaIndex(
				[&](int) {
					const int value = rolls[cursor];
					++cursor;
					return value;
				},
				skip,
				10
			);
			std::string table = "{";
			for (std::size_t i = 0; i < rolls.size(); ++i) {
				if (i != 0) {
					table += ",";
				}
				table += std::to_string(rolls[i]);
			}
			table += "}";
			const std::string call = "shop_random_poponka(" + table + ", " +
				std::to_string(skip) + ")";
			if (!engine.LoadString(call, "shop poponka", &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "shop_value", &actual, &error)) {
				Check(actual == expected, "random poponka shadow " + call);
			}
		}
	}

	for (int buy : {-5, 0, 3, 10}) {
		for (int count : {-2, 0, 4}) {
			for (int quantity : {0, 5}) {
				const int expected =
					core::ClampBuyCounter(buy, count, quantity);
				const std::string call = "shop_buy_counter(" +
					std::to_string(buy) + ", " + std::to_string(count) + ", " +
					std::to_string(quantity) + ")";
				if (!engine.LoadString(call, "shop buy counter", &error)) {
					continue;
				}
				double actual = 0;
				if (Eval(engine, "shop_value", &actual, &error)) {
					Check(actual == expected, "buy counter shadow " + call);
				}
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
