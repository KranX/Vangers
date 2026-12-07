#include "core/diagen_rules.h"
#include "script/script_engine.h"
#include "script/script_host.h"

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

struct Cell {
	vangers::core::DialogCellStatus status = vangers::core::DialogCellStatus::Empty;
	bool accessible = false;
	bool empty = false;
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
			"for i = 1, #cells do diagen_status[i] = cells[i].status end end",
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

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
