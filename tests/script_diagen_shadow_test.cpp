#include "core/diagen_rules.h"
#include "core/dialog_rules.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <cstdint>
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

std::string IntTable(const std::vector<int> &values) {
	std::string text = "{";
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i != 0) {
			text += ",";
		}
		text += std::to_string(values[i]);
	}
	text += "}";
	return text;
}

std::string BoolTable(const std::vector<bool> &values) {
	std::string text = "{";
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i != 0) {
			text += ",";
		}
		text += values[i] ? "true" : "false";
	}
	text += "}";
	return text;
}

std::string AccessTokensLua(
	const std::vector<vangers::core::DialogAccessToken> &tokens
) {
	using vangers::core::DialogAccessKind;
	std::string text = "{";
	for (std::size_t i = 0; i < tokens.size(); ++i) {
		if (i != 0) {
			text += ",";
		}
		switch (tokens[i].kind) {
		case DialogAccessKind::Value:
			text += std::string("{kind=\"value\",value=") +
				(tokens[i].value ? "true}" : "false}");
			break;
		case DialogAccessKind::Open:
			text += "{kind=\"open\"}";
			break;
		case DialogAccessKind::Close:
			text += "{kind=\"close\"}";
			break;
		case DialogAccessKind::And:
			text += "{kind=\"and\"}";
			break;
		case DialogAccessKind::Or:
			text += "{kind=\"or\"}";
			break;
		}
	}
	text += "}";
	return text;
}

struct Cell {
	vangers::core::DialogCellStatus status = vangers::core::DialogCellStatus::Empty;
	bool accessible = false;
	bool empty = false;
};

struct FlowCell {
	int status = static_cast<int>(vangers::core::DialogCellStatus::Dormant);
	bool waiting = false;
	bool looping = false;
};

int Locate(std::vector<Cell> &cells, bool clear_status) {
	return vangers::core::LocateActiveDialogCell(
		static_cast<int>(cells.size()),
		[&cells](int i) { return static_cast<int>(cells[i].status); },
		[&cells](int i) { return cells[i].accessible; },
		[&cells](int i) { return cells[i].empty; },
		[&cells](int i, vangers::core::DialogCellStatus status) { cells[i].status = status; },
		clear_status
	);
}

void ActivateCore(std::vector<FlowCell> &cells, int width, int height, int x, int y) {
	vangers::core::ActivateDialogCell(
		x,
		y,
		width,
		height,
		[&cells, width](int cx, int cy) { return cells[cy * width + cx].status; },
		[&cells, width](int cx, int cy, vangers::core::DialogCellStatus status) {
			cells[cy * width + cx].status = static_cast<int>(status);
		},
		[&cells, width](int cx, int cy) { return cells[cy * width + cx].waiting; }
	);
}

void FinishCore(std::vector<FlowCell> &cells, int width, int height) {
	vangers::core::FinishDialogRoom(
		width,
		height,
		[&cells, width](int x, int y) { return cells[y * width + x].status; },
		[&cells, width](int x, int y, vangers::core::DialogCellStatus status) {
			cells[y * width + x].status = static_cast<int>(status);
		},
		[&cells](int index) { return cells[index].looping; },
		[&cells, width](int x, int y) { return cells[y * width + x].waiting; }
	);
}

bool HasActive(std::vector<Cell> &cells, bool clear_status) {
	return vangers::core::HasActiveDialogCell(
		static_cast<int>(cells.size()),
		[&cells](int i) { return static_cast<int>(cells[i].status); },
		[&cells](int i) { return cells[i].accessible; },
		[&cells](int i) { return cells[i].empty; },
		clear_status
	);
}

void CheckFlowStatuses(
	vangers::script::ScriptEngine &engine,
	const std::vector<FlowCell> &cells,
	const std::string &call,
	std::string *error
) {
	for (std::size_t i = 0; i < cells.size(); ++i) {
		double status = 0;
		if (!Eval(engine, "diagen_status[" + std::to_string(i + 1) + "]", &status, error)) {
			return;
		}
		Check(
			status == cells[i].status,
			"diagen flow status " + call,
			"cell " + std::to_string(i)
		);
	}
}

std::string LuaQuote(const std::string &text) {
	std::string quoted = "\"";
	for (char c : text) {
		if (c == '\\' || c == '"') {
			quoted += '\\';
		}
		quoted += c;
	}
	quoted += '"';
	return quoted;
}

std::string LuaValues(const std::vector<std::pair<std::string, std::string>> &values) {
	std::string text = "{";
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i != 0) {
			text += ",";
		}
		text += "[" + LuaQuote(values[i].first) + "]=" + LuaQuote(values[i].second);
	}
	text += "}";
	return text;
}

const char *FindValue(
	const std::vector<std::pair<std::string, std::string>> &values,
	const std::string &name
) {
	for (const auto &entry : values) {
		if (entry.first == name) {
			return entry.second.c_str();
		}
	}
	return nullptr;
}

void CheckExpansion(
	vangers::script::ScriptEngine &engine,
	const std::string &phrase,
	const std::vector<std::pair<std::string, std::string>> &values,
	std::string *error
) {
	const vangers::core::DialogPhraseExpansion expected =
		vangers::core::ExpandDialogPhrase(phrase, [&values](const std::string &name) {
			return FindValue(values, name);
		});
	const std::string call = "diagen_expand(" + LuaQuote(phrase) + ", " +
		LuaValues(values) + ", " + LuaQuote(expected.text) + ")";
	if (!engine.LoadString(call, "diagen expand", error)) {
		Check(false, "call " + call, *error);
		return;
	}
	double text_ok = 0;
	double replaced = 0;
	double malformed = 0;
	double too_long = 0;
	if (!Eval(engine, "diagen_expand_text_ok", &text_ok, error) ||
		!Eval(engine, "diagen_expand_replaced", &replaced, error) ||
		!Eval(engine, "diagen_expand_malformed", &malformed, error) ||
		!Eval(engine, "diagen_expand_too_long", &too_long, error)) {
		return;
	}
	Check(text_ok != 0.0, "diagen expand text " + call);
	Check((replaced != 0.0) == expected.replaced, "diagen expand replaced " + call);
	Check((malformed != 0.0) == expected.malformed, "diagen expand malformed " + call);
	Check((too_long != 0.0) == expected.too_long, "diagen expand too long " + call);
}

const char *SpecialRequestName(vangers::core::DialogSpecialRequest request) {
	using vangers::core::DialogSpecialRequest;
	switch (request) {
	case DialogSpecialRequest::Prefix:
		return "prefix";
	case DialogSpecialRequest::Postfix:
		return "postfix";
	case DialogSpecialRequest::Empty:
		return "empty";
	case DialogSpecialRequest::End:
		return "end";
	case DialogSpecialRequest::Block:
		return "block";
	case DialogSpecialRequest::Out:
		return "out";
	case DialogSpecialRequest::Dead:
		return "dead";
	}
	return "?";
}

const char *SpecialPhraseName(vangers::core::DialogSpecialPhrase phrase) {
	using vangers::core::DialogSpecialPhrase;
	switch (phrase) {
	case DialogSpecialPhrase::None:
		return "none";
	case DialogSpecialPhrase::Prefix:
		return "prefix";
	case DialogSpecialPhrase::Postfix:
		return "postfix";
	case DialogSpecialPhrase::Empty:
		return "empty";
	case DialogSpecialPhrase::End:
		return "end";
	case DialogSpecialPhrase::EndEmpty:
		return "end_empty";
	case DialogSpecialPhrase::Block:
		return "block";
	case DialogSpecialPhrase::Out:
		return "out";
	case DialogSpecialPhrase::Dead:
		return "dead";
	case DialogSpecialPhrase::LastLetter:
		return "last_letter";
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
	Check(host.Load("dialogs/diagen.lua", &error), "load diagen rules", error);
	Check(
		engine.LoadString(
			"function diagen_answer(solid, levels, lindex, level) "
			"diagen_index = vangers.dialogs.diagen.answer_index(solid, levels, lindex, level) end "
			"function diagen_variant(subject, variants, comments, codes, expected_comment) "
			"local code, comment = "
			"vangers.dialogs.diagen.variant_code(subject, variants, comments, codes) "
			"diagen_code = code "
			"diagen_comment_ok = (comment == expected_comment) and 1 or 0 end "
			"function diagen_locate(statuses, accessible, empty, clear_status) "
			"local cells = {} "
			"for i = 1, #statuses do "
			"cells[i] = { status = statuses[i], accessible = accessible[i], empty = empty[i] } "
			"end "
			"diagen_index = vangers.dialogs.diagen.locate_cell(cells, clear_status) "
			"diagen_status = {} "
			"for i = 1, #cells do diagen_status[i] = cells[i].status end end "
			"function diagen_make_flow(statuses, waiting, looping) "
			"diagen_cells = {} "
			"for i = 1, #statuses do "
			"diagen_cells[i] = { status = statuses[i], waiting = waiting[i], looping = looping[i] } "
			"end end "
			"function diagen_activate(width, height, x, y) "
			"vangers.dialogs.diagen.activate_cell(diagen_cells, width, height, x, y) "
			"diagen_status = {} "
			"for i = 1, #diagen_cells do diagen_status[i] = diagen_cells[i].status end end "
			"function diagen_finish(width, height) "
			"vangers.dialogs.diagen.finish_room(diagen_cells, width, height) "
			"diagen_status = {} "
			"for i = 1, #diagen_cells do diagen_status[i] = diagen_cells[i].status end end "
			"function diagen_has(statuses, accessible, empty, clear_status) "
			"local cells = {} "
			"for i = 1, #statuses do "
			"cells[i] = { status = statuses[i], accessible = accessible[i], empty = empty[i] } "
			"end "
			"diagen_active_flag = vangers.dialogs.diagen.has_active_cell(cells, clear_status) "
			"and 1 or 0 end "
			"function diagen_expand(phrase, values, expected) "
			"local r = vangers.dialogs.diagen.expand_phrase(phrase, values) "
			"diagen_expand_text_ok = (r.text == expected) and 1 or 0 "
			"diagen_expand_replaced = r.replaced and 1 or 0 "
			"diagen_expand_malformed = r.malformed and 1 or 0 "
			"diagen_expand_too_long = r.too_long and 1 or 0 end "
			"function diagen_special(request, has_room, has_variant, clear_status, "
			"room_prefix_p, spummy_death) diagen_special_phrase = "
			"vangers.dialogs.diagen.select_special_phrase(request, has_room, "
			"has_variant, clear_status, room_prefix_p, spummy_death) end "
			"function diagen_session(bios, room_v, boora) "
			"local s = vangers.dialogs.diagen.session_start(bios, room_v, boora) "
			"diagen_session_level = s.level "
			"diagen_session_solid = s.solid_query and 1 or 0 "
			"diagen_session_empty = s.escave_empty and 1 or 0 end "
			"function diagen_access(tokens) "
			"local value, message = vangers.dialogs.diagen.evaluate_access(tokens) "
			"diagen_access_value = value "
			"diagen_access_error = message ~= nil and 1 or 0 end; "
			"function diagen_cycle(has_escaves, unavailable) diagen_cycle_ok = "
			"vangers.dialogs.diagen.cycle_exists(has_escaves, unavailable) "
			"and 1 or 0 end; "
			"function diagen_promote(status) diagen_effect_status = "
			"vangers.dialogs.diagen.promote_status(status) end; "
			"function diagen_degrade(status) local p = "
			"vangers.dialogs.diagen.degrade_status(status) "
			"diagen_effect_status = p.status "
			"diagen_effect_luck = p.luck_delta "
			"diagen_effect_reset = p.reset_game_results and 1 or 0 end; "
			"function diagen_weezyk(make) diagen_effect_status = "
			"vangers.dialogs.diagen.weezyk_status(make) end; "
			"function diagen_race_wait(wait) diagen_effect_status = "
			"vangers.dialogs.diagen.scale_race_wait(wait) end; "
			"function diagen_credit(credits, delta) diagen_effect_status = "
			"vangers.dialogs.diagen.apply_credit_delta(credits, delta) end; "
			"function diagen_cap(credits, cap) diagen_effect_status = "
			"vangers.dialogs.diagen.cap_credits(credits, cap) end; "
			"function diagen_fury(level, increase) diagen_effect_status = "
			"increase and vangers.dialogs.diagen.increase_fury_level(level) "
			"or vangers.dialogs.diagen.decrease_fury_level(level) end",
			"diagen wrapper",
			&error
		),
		"define diagen wrapper",
		error
	);

	// Answer selection: exhaustive small level tables, both solid and
	// progressive queries, including out-of-range lindex values.
	for (int nanswer = 0; nanswer <= 3; ++nanswer) {
		int combinations = 1;
		for (int i = 0; i < nanswer; ++i) {
			combinations *= 3;
		}
		for (int combination = 0; combination < combinations; ++combination) {
			std::vector<int> levels;
			int code = combination;
			for (int i = 0; i < nanswer; ++i) {
				levels.push_back(code % 3);
				code /= 3;
			}
			for (int solid = 0; solid <= 1; ++solid) {
				for (int lindex = 0; lindex <= nanswer + 1; ++lindex) {
					for (int level = 0; level <= 3; ++level) {
						const int expected = core::SelectDialogAnswerIndex(
							solid != 0,
							levels.data(),
							nanswer,
							level,
							lindex
						);
						const std::string call = "diagen_answer(" +
							std::string(solid ? "true" : "false") + ", " + IntTable(levels) +
							", " + std::to_string(lindex) + ", " + std::to_string(level) + ")";
						if (!engine.LoadString(call, "diagen answer", &error)) {
							Check(false, "call " + call, error);
							continue;
						}
						double actual = 0;
						if (!Eval(engine, "diagen_index", &actual, &error)) {
							continue;
						}
						Check(
							actual == expected,
							"diagen answer shadow " + call,
							std::to_string(static_cast<int>(actual)) + " != " +
								std::to_string(expected)
						);
					}
				}
			}
		}
	}

	// Variant lookup: first match wins, missing subjects keep code 0 and the
	// comment unset, zero codes and empty comments are preserved.
	struct VariantCase {
		const char *subject;
		const char *variants;
		const char *comments;
		const char *codes;
		int expected_code;
		const char *expected_comment;
	};
	const VariantCase variant_cases[] = {
		{"b", "{\"a\",\"b\",\"c\"}", "{\"ca\",\"cb\",\"cc\"}", "{10,20,30}", 20, "\"cb\""},
		{"a", "{\"a\",\"b\",\"c\"}", "{\"ca\",\"cb\",\"cc\"}", "{10,20,30}", 10, "\"ca\""},
		{"z", "{\"a\",\"b\",\"c\"}", "{\"ca\",\"cb\",\"cc\"}", "{10,20,30}", 0, "nil"},
		{"", "{\"a\",\"b\",\"c\"}", "{\"ca\",\"cb\",\"cc\"}", "{10,20,30}", 0, "nil"},
		{"a", "{\"a\",\"a\"}", "{\"first\",\"second\"}", "{1,2}", 1, "\"first\""},
		{"a", "{\"a\"}", "{\"\"}", "{0}", 0, "\"\""},
		{"a", "{}", "{}", "{}", 0, "nil"},
	};
	for (const VariantCase &test : variant_cases) {
		const std::string call = "diagen_variant(\"" + std::string(test.subject) + "\", " +
			test.variants + ", " + test.comments + ", " + test.codes + ", " +
			test.expected_comment + ")";
		if (!engine.LoadString(call, "diagen variant", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double code = 0;
		double comment_ok = 0;
		if (!Eval(engine, "diagen_code", &code, &error) ||
			!Eval(engine, "diagen_comment_ok", &comment_ok, &error)) {
			continue;
		}
		Check(code == test.expected_code, "diagen variant code " + call);
		Check(comment_ok != 0.0, "diagen variant comment " + call);
	}

	// Cell scan: every status combination for two cells, all accessibility and
	// emptiness masks, with and without room-wide clearing.
	for (int first = 0; first <= 6; ++first) {
		for (int second = 0; second <= 6; ++second) {
			for (int accessible_mask = 0; accessible_mask < 4; ++accessible_mask) {
				for (int empty_mask = 0; empty_mask < 4; ++empty_mask) {
					for (int clear = 0; clear <= 1; ++clear) {
						std::vector<Cell> cells(2);
						cells[0].status = static_cast<core::DialogCellStatus>(first);
						cells[1].status = static_cast<core::DialogCellStatus>(second);
						cells[0].accessible = (accessible_mask & 1) != 0;
						cells[1].accessible = (accessible_mask & 2) != 0;
						cells[0].empty = (empty_mask & 1) != 0;
						cells[1].empty = (empty_mask & 2) != 0;

						std::vector<Cell> expected_cells = cells;
						const int expected = Locate(expected_cells, clear != 0);

						const std::string statuses = "{" + std::to_string(first) + "," +
							std::to_string(second) + "}";
						const std::string accessible = "{" +
							std::string(cells[0].accessible ? "true" : "false") + "," +
							std::string(cells[1].accessible ? "true" : "false") + "}";
						const std::string empty = "{" +
							std::string(cells[0].empty ? "true" : "false") + "," +
							std::string(cells[1].empty ? "true" : "false") + "}";
						const std::string call = "diagen_locate(" + statuses + ", " + accessible +
							", " + empty + ", " + (clear ? "true" : "false") + ")";
						if (!engine.LoadString(call, "diagen locate", &error)) {
							Check(false, "call " + call, error);
							continue;
						}
						double index = 0;
						if (!Eval(engine, "diagen_index", &index, &error)) {
							continue;
						}
						Check(index == expected, "diagen locate index " + call);
						for (int i = 0; i < 2; ++i) {
							double status = 0;
							if (!Eval(
									engine,
									"diagen_status[" + std::to_string(i + 1) + "]",
									&status,
									&error
								)) {
								break;
							}
							Check(
								status == static_cast<int>(expected_cells[i].status),
								"diagen locate status " + call,
								"cell " + std::to_string(i)
							);
						}
					}
				}
			}
		}
	}

	// Empty-session scan: same combinations as the active-cell locator, but the
	// waiting/opened cells are not mutated.
	for (int first = 0; first <= 6; ++first) {
		for (int second = 0; second <= 6; ++second) {
			for (int accessible_mask = 0; accessible_mask < 4; ++accessible_mask) {
				for (int empty_mask = 0; empty_mask < 4; ++empty_mask) {
					for (int clear = 0; clear <= 1; ++clear) {
						std::vector<Cell> cells(2);
						cells[0].status = static_cast<core::DialogCellStatus>(first);
						cells[1].status = static_cast<core::DialogCellStatus>(second);
						cells[0].accessible = (accessible_mask & 1) != 0;
						cells[1].accessible = (accessible_mask & 2) != 0;
						cells[0].empty = (empty_mask & 1) != 0;
						cells[1].empty = (empty_mask & 2) != 0;

						const bool expected = HasActive(cells, clear != 0);
						const std::string call = "diagen_has({" + std::to_string(first) +
							"," + std::to_string(second) + "}, {" +
							std::string(cells[0].accessible ? "true" : "false") + "," +
							std::string(cells[1].accessible ? "true" : "false") + "}, {" +
							std::string(cells[0].empty ? "true" : "false") + "," +
							std::string(cells[1].empty ? "true" : "false") + "}, " +
							(clear ? "true" : "false") + ")";
						if (!engine.LoadString(call, "diagen has", &error)) {
							Check(false, "call " + call, error);
							continue;
						}
						double active = 0;
						if (!Eval(engine, "diagen_active_flag", &active, &error)) {
							continue;
						}
						Check((active != 0.0) == expected, "diagen has shadow " + call);
					}
				}
			}
		}
	}

	// Grid flow: deterministic pseudo-random 3x3/4x3 rooms covering dormancy
	// propagation, command-waiting cells, looping cells and out-of-range starts.
	std::uint32_t random_state = 0x5eed1234u;
	auto next_random = [&random_state]() {
		random_state = random_state * 1664525u + 1013904223u;
		return random_state >> 8;
	};
	for (int iteration = 0; iteration < 300; ++iteration) {
		const int width = 3 + static_cast<int>(next_random() % 2);
		const int height = 3;
		std::vector<int> statuses;
		std::vector<bool> waiting;
		std::vector<bool> looping;
		std::vector<FlowCell> cells;
		for (int i = 0; i < width * height; ++i) {
			FlowCell cell;
			cell.status = static_cast<int>(next_random() % 7);
			cell.waiting = (next_random() & 1) != 0;
			cell.looping = (next_random() & 1) != 0;
			cells.push_back(cell);
			statuses.push_back(cell.status);
			waiting.push_back(cell.waiting);
			looping.push_back(cell.looping);
		}
		const int x = static_cast<int>(next_random() % static_cast<unsigned>(width + 2)) - 1;
		const int y = static_cast<int>(next_random() % static_cast<unsigned>(height + 2)) - 1;
		const std::string prefix = "diagen_make_flow(" + IntTable(statuses) + ", " +
			BoolTable(waiting) + ", " + BoolTable(looping) + ") ";

		std::vector<FlowCell> expected = cells;
		ActivateCore(expected, width, height, x, y);
		const std::string activate_call = prefix + "diagen_activate(" +
			std::to_string(width) + ", " + std::to_string(height) + ", " +
			std::to_string(x + 1) + ", " + std::to_string(y + 1) + ")";
		if (!engine.LoadString(activate_call, "diagen activate", &error)) {
			Check(false, "call " + activate_call, error);
			continue;
		}
		CheckFlowStatuses(engine, expected, activate_call, &error);

		std::vector<FlowCell> finish_expected = cells;
		FinishCore(finish_expected, width, height);
		const std::string finish_call = prefix + "diagen_finish(" +
			std::to_string(width) + ", " + std::to_string(height) + ")";
		if (!engine.LoadString(finish_call, "diagen finish", &error)) {
			Check(false, "call " + finish_call, error);
			continue;
		}
		CheckFlowStatuses(engine, finish_expected, finish_call, &error);
	}

	// Phrase expansion: fixed references, unknown names, malformed markers,
	// too-long values and a deterministic token mix.
	const std::vector<std::pair<std::string, std::string>> base_values = {
		{"Var0", "a"},
		{"Var1", "bb"},
		{"Var2", "ccc"},
		{"Var3", ""},
	};
	const char *fixed_phrases[] = {
		"plain text",
		"$(Var0) rocks",
		"$(Var0)-$(Var1)",
		"$(Missing)",
		"$(Var2)$(Var1)$(Var0)",
		"$(Var3)",
		"$X",
		"$(Var0",
		"$(Var0) \"quoted\" \\ tail",
	};
	for (const char *phrase : fixed_phrases) {
		CheckExpansion(engine, phrase, base_values, &error);
	}
	std::vector<std::pair<std::string, std::string>> long_values = base_values;
	long_values[0].second = "toolong";
	CheckExpansion(engine, "$(Var0)", long_values, &error);
	long_values[0].second = "abcd";
	CheckExpansion(engine, "$(Var0)", long_values, &error);
	CheckExpansion(
		engine,
		"$(A)",
		std::vector<std::pair<std::string, std::string>>{{"A", ""}},
		&error
	);

	const char *tokens[] = {
		"$(Var0)",
		"$(Var1)",
		"$(Var2)",
		"$(Var3)",
		"$(Missing)",
		" text ",
		"-",
	};
	for (int iteration = 0; iteration < 100; ++iteration) {
		const int count = 1 + static_cast<int>(next_random() % 4);
		std::string phrase;
		for (int i = 0; i < count; ++i) {
			phrase += tokens[next_random() % 7];
		}
		CheckExpansion(engine, phrase, base_values, &error);
	}

	const core::DialogSpecialRequest special_requests[] = {
		core::DialogSpecialRequest::Prefix,
		core::DialogSpecialRequest::Postfix,
		core::DialogSpecialRequest::Empty,
		core::DialogSpecialRequest::End,
		core::DialogSpecialRequest::Block,
		core::DialogSpecialRequest::Out,
		core::DialogSpecialRequest::Dead,
	};
	for (core::DialogSpecialRequest request : special_requests) {
		for (int has_room = 0; has_room < 2; ++has_room) {
			for (int has_variant = 0; has_variant < 2; ++has_variant) {
				for (int clear_status = 0; clear_status < 2; ++clear_status) {
					for (int room_prefix_p = 0; room_prefix_p < 2; ++room_prefix_p) {
						for (int spummy_death = 0; spummy_death < 2; ++spummy_death) {
							core::DialogSpecialView view;
							view.has_room = has_room != 0;
							view.has_variant = has_variant != 0;
							view.clear_status = clear_status != 0;
							view.room_prefix_p = room_prefix_p != 0;
							view.spummy_death = spummy_death != 0;
							const core::DialogSpecialPhrase expected =
								core::SelectDialogSpecialPhrase(request, view);
							const std::string call =
								"diagen_special('" + std::string(SpecialRequestName(request)) +
								"', " + (has_room ? "true" : "false") + ", " +
								(has_variant ? "true" : "false") + ", " +
								(clear_status ? "true" : "false") + ", " +
								(room_prefix_p ? "true" : "false") + ", " +
								(spummy_death ? "true" : "false") + ")";
							if (!engine.LoadString(call, "diagen special", &error)) {
								Check(false, "call " + call, error);
								continue;
							}
							double actual = 0;
							if (!Eval(
									engine,
									"(diagen_special_phrase == '" +
										std::string(SpecialPhraseName(expected)) +
										"' and 1 or 0)",
									&actual,
									&error
								)) {
								continue;
							}
							Check(actual == 1.0, "special phrase shadow " + call);
						}
					}
				}
			}
		}
	}

	for (int bios = -1; bios <= 5; ++bios) {
		for (bool room_v : {false, true}) {
			for (bool boora : {false, true}) {
				const core::DialogSessionStart expected =
					core::PlanDialogSessionStart(bios, room_v, boora);
				const std::string call = "diagen_session(" + std::to_string(bios) + ", " +
					(room_v ? "true" : "false") + ", " + (boora ? "true" : "false") + ")";
				if (!engine.LoadString(call, "diagen session", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double level = 0;
				double solid = 0;
				double empty = 0;
				if (!Eval(engine, "diagen_session_level", &level, &error) ||
					!Eval(engine, "diagen_session_solid", &solid, &error) ||
					!Eval(engine, "diagen_session_empty", &empty, &error)) {
					continue;
				}
				Check(
					level == expected.level &&
						(solid != 0.0) == expected.solid_query &&
						(empty != 0.0) == expected.escave_empty,
					"diagen session shadow " + call
				);
			}
		}
	}

	// ACCESS expression composition: values, AND/OR, nesting and malformed
	// token streams must match the Lua mirror exactly.
	using core::DialogAccessKind;
	const auto value = [](bool v) {
		core::DialogAccessToken token;
		token.kind = DialogAccessKind::Value;
		token.value = v;
		return token;
	};
	const auto op = [](DialogAccessKind kind) {
		core::DialogAccessToken token;
		token.kind = kind;
		return token;
	};
	std::vector<std::vector<core::DialogAccessToken>> access_cases = {
		{},
		{value(true)},
		{value(false)},
		{value(true), op(DialogAccessKind::And), value(false)},
		{value(true), op(DialogAccessKind::Or), value(false)},
		{value(false), op(DialogAccessKind::And), value(true),
		 op(DialogAccessKind::Or), value(true)},
		{op(DialogAccessKind::Open), value(true), op(DialogAccessKind::Or),
		 value(false), op(DialogAccessKind::Close), op(DialogAccessKind::And),
		 value(false)},
		{op(DialogAccessKind::Open), op(DialogAccessKind::Open), value(true),
		 op(DialogAccessKind::And), value(false), op(DialogAccessKind::Close),
		 op(DialogAccessKind::Or), value(true), op(DialogAccessKind::Close)},
	};
	for (int mask = 0; mask < 8; ++mask) {
		for (int first_op = 0; first_op < 2; ++first_op) {
			for (int second_op = 0; second_op < 2; ++second_op) {
				std::vector<core::DialogAccessToken> tokens;
				tokens.push_back(value((mask & 1) != 0));
				tokens.push_back(op(
					first_op == 0 ? DialogAccessKind::And : DialogAccessKind::Or
				));
				tokens.push_back(value((mask & 2) != 0));
				tokens.push_back(op(
					second_op == 0 ? DialogAccessKind::And : DialogAccessKind::Or
				));
				tokens.push_back(value((mask & 4) != 0));
				access_cases.push_back(tokens);
			}
		}
	}
	for (const std::vector<core::DialogAccessToken> &tokens : access_cases) {
		std::string access_error;
		const int expected = core::EvaluateDialogAccess(tokens, &access_error);
		Check(access_error.empty(), "access core accepts well-formed expression");
		const std::string call = "diagen_access(" + AccessTokensLua(tokens) + ")";
		if (!engine.LoadString(call, "diagen access", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double lua_error = 0;
		double lua_value = 0;
		if (!Eval(engine, "diagen_access_error", &lua_error, &error) ||
			!Eval(engine, "diagen_access_value ~= nil and 1 or 0", &lua_value, &error)) {
			continue;
		}
		Check(lua_error == 0.0, "access lua rejects nothing " + call);
		if (lua_value != 0.0) {
			double value_result = 0;
			if (!Eval(engine, "diagen_access_value", &value_result, &error)) {
				continue;
			}
			Check(value_result == expected, "access shadow " + call);
		} else {
			Check(false, "access lua returned nil " + call);
		}
	}

	const std::vector<std::vector<core::DialogAccessToken>> malformed = {
		{op(DialogAccessKind::Open), value(true)},
		{op(DialogAccessKind::Open), value(true), op(DialogAccessKind::Open),
		 value(false), op(DialogAccessKind::Close)},
	};
	for (const std::vector<core::DialogAccessToken> &tokens : malformed) {
		std::string access_error;
		core::EvaluateDialogAccess(tokens, &access_error);
		Check(!access_error.empty(), "access core rejects malformed expression");
		const std::string call = "diagen_access(" + AccessTokensLua(tokens) + ")";
		if (!engine.LoadString(call, "diagen access", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double lua_error = 0;
		if (!Eval(engine, "diagen_access_error", &lua_error, &error)) {
			continue;
		}
		Check(lua_error != 0.0, "access lua rejects malformed " + call);
	}

	for (int has_escaves = 0; has_escaves < 2; ++has_escaves) {
		for (int unavailable = 0; unavailable < 2; ++unavailable) {
			const bool expected =
				core::DialogCycleExists(has_escaves != 0, unavailable != 0);
			const std::string call = "diagen_cycle(" +
				std::string(has_escaves ? "true" : "false") + ", " +
				std::string(unavailable ? "true" : "false") + ")";
			if (!engine.LoadString(call, "diagen cycle", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "diagen_cycle_ok", &actual, &error)) {
				continue;
			}
			Check((actual != 0.0) == expected, "dialog cycle shadow " + call);
		}
	}

	for (int status : {-1, 0, 1, 3, 5}) {
		const int promoted = core::PromoteDialogStatus(status);
		const core::DialogDegrade degraded = core::DegradeDialogStatus(status);
		const std::string promote_call =
			"diagen_promote(" + std::to_string(status) + ")";
		const std::string degrade_call =
			"diagen_degrade(" + std::to_string(status) + ")";
		double actual_status = 0;
		double actual_luck = 0;
		double actual_reset = 0;
		if (engine.LoadString(promote_call, "diagen promote", &error) &&
			Eval(engine, "diagen_effect_status", &actual_status, &error)) {
			Check(actual_status == promoted, "dialog promote shadow " + promote_call);
		}
		if (engine.LoadString(degrade_call, "diagen degrade", &error) &&
			Eval(engine, "diagen_effect_status", &actual_status, &error) &&
			Eval(engine, "diagen_effect_luck", &actual_luck, &error) &&
			Eval(engine, "diagen_effect_reset", &actual_reset, &error)) {
			Check(
				actual_status == degraded.status &&
					actual_luck == degraded.luck_delta &&
					(actual_reset != 0.0) == degraded.reset_game_results,
				"dialog degrade shadow " + degrade_call
			);
		}
	}

	for (int make = 0; make < 2; ++make) {
		const int expected = core::DialogWeezykStatus(make != 0);
		const std::string call =
			"diagen_weezyk(" + std::string(make ? "true" : "false") + ")";
		if (engine.LoadString(call, "diagen weezyk", &error)) {
			double actual = 0;
			if (Eval(engine, "diagen_effect_status", &actual, &error)) {
				Check(actual == expected, "dialog weezyk shadow " + call);
			}
		}
	}

	for (int wait : {-5, 0, 1, 5, 6, 11, 600}) {
		const int expected = core::ScaleDialogRaceWait(wait);
		const std::string call = "diagen_race_wait(" + std::to_string(wait) + ")";
		if (engine.LoadString(call, "diagen race wait", &error)) {
			double actual = 0;
			if (Eval(engine, "diagen_effect_status", &actual, &error)) {
				Check(actual == expected, "dialog race wait shadow " + call);
			}
		}
	}

	for (int credits : {-100, 0, 600, 5000}) {
		for (int delta : {-10000, -1000, 0, 3000, 5000}) {
			const int expected = core::ApplyDialogCreditDelta(credits, delta);
			const std::string call = "diagen_credit(" + std::to_string(credits) +
				", " + std::to_string(delta) + ")";
			if (engine.LoadString(call, "diagen credit", &error)) {
				double actual = 0;
				if (Eval(engine, "diagen_effect_status", &actual, &error)) {
					Check(actual == expected, "dialog credit shadow " + call);
				}
			}
		}
		const int capped = core::CapDialogCredits(credits, 600);
		const std::string cap_call =
			"diagen_cap(" + std::to_string(credits) + ", 600)";
		if (engine.LoadString(cap_call, "diagen cap", &error)) {
			double actual = 0;
			if (Eval(engine, "diagen_effect_status", &actual, &error)) {
				Check(actual == capped, "dialog cap shadow " + cap_call);
			}
		}
	}

	for (int level : {-1, 0, 1, 5}) {
		for (int increase = 0; increase < 2; ++increase) {
			const int expected = increase != 0
				? core::IncreaseFuryLevel(level)
				: core::DecreaseFuryLevel(level);
			const std::string call = "diagen_fury(" + std::to_string(level) +
				", " + (increase ? "true" : "false") + ")";
			if (engine.LoadString(call, "diagen fury", &error)) {
				double actual = 0;
				if (Eval(engine, "diagen_effect_status", &actual, &error)) {
					Check(actual == expected, "dialog fury shadow " + call);
				}
			}
		}
	}

	Check(
		engine.LoadString(
			"function diagen_apply(name, e, b, s, z, luck, credits, fury, wait, "
			"ker, pip) local r = vangers.dialogs.diagen.apply_command(name, {"
			"eStatus=e, bStatus=b, sStatus=s, zStatus=z, luck=luck, "
			"credits=credits, fury=fury, race_wait=wait, game_ker_result=ker, "
			"game_pip_result=pip}) "
			"if not r then diagen_apply_ok = 0 return end "
			"diagen_apply_ok = 1 "
			"diagen_e = r.state.eStatus diagen_b = r.state.bStatus "
			"diagen_s = r.state.sStatus diagen_z = r.state.zStatus "
			"diagen_luck = r.state.luck diagen_credits = r.state.credits "
			"diagen_fury = r.state.fury diagen_wait = r.state.race_wait "
			"diagen_ker = r.state.game_ker_result diagen_pip = r.state.game_pip_result "
			"diagen_continue = r.state.continue_count "
			"diagen_clear = r.state.clear and 1 or 0 "
			"diagen_coming = r.state.coming_counter_zero and 1 or 0 "
			"diagen_rube = r.state.rubeecated and 1 or 0 "
			"diagen_action = r.actions[1] or '' end",
			"diagen command wrapper",
			&error
		),
		"define diagen command wrapper",
		error
	);

	const char *promotions[] = {"ePromotion", "bPromotion", "sPromotion"};
	for (int index = 0; index < 3; ++index) {
		const std::string call = "diagen_apply('" + std::string(promotions[index]) +
			"', 1, 2, 3, 4, 5, 6, 7, 8, 9, 10)";
		if (!engine.LoadString(call, "diagen promotion", &error)) {
			continue;
		}
		double e = 0;
		double b = 0;
		double s = 0;
		if (!Eval(engine, "diagen_e", &e, &error) ||
			!Eval(engine, "diagen_b", &b, &error) ||
			!Eval(engine, "diagen_s", &s, &error)) {
			continue;
		}
		const int expected = core::PromoteDialogStatus(index + 1);
		Check(
			(index == 0 ? e : index == 1 ? b : s) == expected,
			"dialog promotion effect " + call
		);
	}

	for (int status : {-1, 0, 1, 5}) {
		const core::DialogDegrade expected = core::DegradeDialogStatus(status);
		const std::string call = "diagen_apply('bDegradation', 0, " +
			std::to_string(status) + ", 0, 0, 7, 100, 3, 300, 8, 9)";
		if (!engine.LoadString(call, "diagen degrade", &error)) {
			continue;
		}
		double b = 0;
		double luck = 0;
		double ker = 0;
		double pip = 0;
		if (!Eval(engine, "diagen_b", &b, &error) ||
			!Eval(engine, "diagen_luck", &luck, &error) ||
			!Eval(engine, "diagen_ker", &ker, &error) ||
			!Eval(engine, "diagen_pip", &pip, &error)) {
			continue;
		}
		Check(
			b == expected.status && luck == 7 + expected.luck_delta &&
				(expected.reset_game_results ? ker == 0 && pip == 0 : true),
			"dialog degradation effect " + call
		);
	}

	struct StatusCase {
		const char *call;
		const char *field;
		double expected;
	};
	const StatusCase status_cases[] = {
		{"diagen_apply('makeWeezyk', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)", "diagen_z",
		 static_cast<double>(core::DialogWeezykStatus(true))},
		{"diagen_apply('registerWeezyk', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)", "diagen_z",
		 static_cast<double>(core::DialogWeezykStatus(false))},
		{"diagen_apply('elr_waiting_decrease', 0, 0, 0, 0, 0, 0, 0, 300, 0, 0)",
		 "diagen_wait", static_cast<double>(core::ScaleDialogRaceWait(300))},
		{"diagen_apply('elp_prize_gift', 0, 0, 0, 0, 0, 10, 0, 0, 0, 0)",
		 "diagen_credits", 3010},
		{"diagen_apply('bbr_prize_gift', 0, 0, 0, 0, 0, 10, 0, 0, 0, 0)",
		 "diagen_credits", 5010},
		{"diagen_apply('penalty1000', 0, 0, 0, 0, 0, 500, 0, 0, 0, 0)",
		 "diagen_credits", 0},
		{"diagen_apply('penalty10000', 0, 0, 0, 0, 0, 500, 0, 0, 0, 0)",
		 "diagen_credits", 0},
		{"diagen_apply('zeroCash', 0, 0, 0, 0, 0, 900, 0, 0, 0, 0)",
		 "diagen_credits", 600},
		{"diagen_apply('fury_level_increase', 0, 0, 0, 0, 0, 0, 3, 0, 0, 0)",
		 "diagen_fury", static_cast<double>(core::IncreaseFuryLevel(3))},
		{"diagen_apply('fury_level_decrease', 0, 0, 0, 0, 0, 0, 3, 0, 0, 0)",
		 "diagen_fury", static_cast<double>(core::DecreaseFuryLevel(3))},
	};
	for (const StatusCase &entry : status_cases) {
		if (!engine.LoadString(entry.call, "diagen status", &error)) {
			Check(false, "run " + std::string(entry.call), error);
			continue;
		}
		double actual = 0;
		if (Eval(engine, entry.field, &actual, &error)) {
			Check(actual == entry.expected, "dialog status effect " + std::string(entry.call));
		}
	}

	const std::string action_calls[][2] = {
		{"abort", "kick_out_from_escave"},
		{"quit", "abort_escave_session"},
		{"block", "block_shop"},
		{"unblock", "unblock_shop"},
		{"key2glorx_gift", "world_link:0:1"},
		{"transition2V", "transition:VigBoo"},
	};
	for (const auto &entry : action_calls) {
		const std::string call = "diagen_apply('" + std::string(entry[0]) +
			"', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)";
		if (!engine.LoadString(call, "diagen action", &error)) {
			continue;
		}
		double ok = 0;
		double match = 0;
		if (!Eval(engine, "diagen_apply_ok", &ok, &error) ||
			!Eval(
				engine,
				"(diagen_action == '" + std::string(entry[1]) + "' and 1 or 0)",
				&match,
				&error
			)) {
			continue;
		}
		Check(ok == 1.0 && match == 1.0, "dialog action effect " + call);
	}

	Check(
		engine.LoadString(
			"diagen_apply('unknownCommand', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)",
			"diagen unknown",
			&error
		),
		"run unknown dialog command",
		error
	);
	double unknown_ok = 1;
	if (Eval(engine, "diagen_apply_ok", &unknown_ok, &error)) {
		Check(unknown_ok == 0, "unknown dialog command fails");
	}

	auto check_turn = [&](const vangers::core::DialogTurnInput &input, const std::string &label) {
		const vangers::core::DialogTurnPlan expected =
			vangers::core::PlanDialogTurn(input);
		std::string chunk =
			"diagen_turn_plan = vangers.dialogs.diagen.plan_turn({ event_out=" +
			std::string(input.event_out ? "true" : "false") + ", molecules={";
		for (const vangers::core::DialogMoleculeState &molecule : input.molecules) {
			chunk += "{ phrase=";
			chunk += molecule.has_phrase ? "'" + molecule.phrase + "'" : "nil";
			chunk += ", mood=" + std::to_string(molecule.mood);
			chunk += ", has_variants=";
			chunk += molecule.has_variants ? "true" : "false";
			chunk += " },";
		}
		chunk += "}, next_index=" + std::to_string(input.next_index + 1);
		chunk += ", end_phrase=";
		chunk += input.has_end_phrase ? "'" + input.end_phrase + "'" : "nil";
		chunk += " })";
		if (!engine.LoadString(chunk, "diagen turn", &error)) {
			Check(false, "run dialog turn " + label, error);
			return;
		}
		double has_phrase = 0;
		double end_session = 0;
		double next_index = 0;
		if (!Eval(engine, "diagen_turn_plan.has_phrase and 1 or 0", &has_phrase, &error) ||
			!Eval(
				engine,
				"diagen_turn_plan.end_session and 1 or 0",
				&end_session,
				&error
			) ||
			!Eval(engine, "diagen_turn_plan.next_index", &next_index, &error)) {
			return;
		}
		bool matches = (has_phrase == 1.0) == expected.has_phrase &&
					   (end_session == 1.0) == expected.end_session &&
					   static_cast<int>(next_index) == expected.next_index + 1;
		if (expected.has_phrase) {
			double phrase_ok = 0;
			double mood = 0;
			double variants = 0;
			if (!Eval(
					engine,
					"diagen_turn_plan.phrase == '" + expected.phrase + "' and 1 or 0",
					&phrase_ok,
					&error
				) ||
				!Eval(engine, "diagen_turn_plan.mood", &mood, &error) ||
				!Eval(
					engine,
					"diagen_turn_plan.has_variants and 1 or 0",
					&variants,
					&error
				)) {
				return;
			}
			matches = matches && phrase_ok == 1.0 && mood == expected.mood &&
					  (variants == 1.0) == expected.has_variants;
		}
		Check(matches, "dialog turn " + label);
	};

	vangers::core::DialogTurnInput turn;
	turn.molecules.push_back(vangers::core::DialogMoleculeState{true, "q1", 3, true});
	turn.molecules.push_back(vangers::core::DialogMoleculeState{false, "", 5, false});
	turn.has_end_phrase = true;
	turn.end_phrase = "end";
	check_turn(turn, "first molecule");

	turn.next_index = 1;
	check_turn(turn, "empty molecule falls back to end");

	turn.next_index = 2;
	check_turn(turn, "exhausted molecules use end phrase");

	turn.next_index = 0;
	turn.event_out = true;
	check_turn(turn, "event out ends immediately");

	vangers::core::DialogTurnInput empty;
	check_turn(empty, "empty room ends without a phrase");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}