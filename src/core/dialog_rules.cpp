#include "dialog_rules.h"

#include <cstring>
#include <string>
#include <vector>

namespace vangers::core {

bool ParseCompareOp(const char *text, CompareOp *op) {
	if (text == nullptr || op == nullptr) {
		return false;
	}
	// The legacy diagen parser only inspected the first two characters, so
	// data such as "===" (B-Zone's HUSKER condition) compared as equality.
	// Keep that permissive prefix behaviour for compatibility with shipped
	// dialog files.
	if (std::strncmp(text, "==", 2) == 0) {
		*op = CompareOp::Equal;
		return true;
	}
	if (std::strncmp(text, ">=", 2) == 0) {
		*op = CompareOp::GreaterEqual;
		return true;
	}
	if (std::strcmp(text, ">") == 0) {
		*op = CompareOp::Greater;
		return true;
	}
	if (std::strncmp(text, "<=", 2) == 0) {
		*op = CompareOp::LessEqual;
		return true;
	}
	if (std::strcmp(text, "<") == 0) {
		*op = CompareOp::Less;
		return true;
	}
	return false;
}

bool CompareInts(CompareOp op, int a, int b) {
	switch (op) {
	case CompareOp::Equal:
		return a == b;
	case CompareOp::GreaterEqual:
		return a >= b;
	case CompareOp::Greater:
		return a > b;
	case CompareOp::LessEqual:
		return a <= b;
	case CompareOp::Less:
		return a < b;
	}
	return false;
}

bool DialogSuccessValue(int roll100, int luck) {
	return roll100 < luck;
}

bool DialogFiascoValue(int roll60, int luck) {
	return roll60 >= luck;
}

DialogTurnPlan PlanDialogTurn(const DialogTurnInput &input) {
	DialogTurnPlan plan;
	plan.next_index = input.next_index;
	if (input.event_out) {
		plan.end_session = true;
		return plan;
	}

	if (input.next_index >= 0 &&
		static_cast<std::size_t>(input.next_index) < input.molecules.size()) {
		const DialogMoleculeState &molecule = input.molecules[input.next_index];
		plan.mood = molecule.mood;
		plan.next_index = input.next_index + 1;
		if (molecule.has_phrase) {
			plan.has_phrase = true;
			plan.phrase = molecule.phrase;
			plan.has_variants = molecule.has_variants;
			return plan;
		}
	}

	if (input.has_end_phrase) {
		plan.has_phrase = true;
		plan.phrase = input.end_phrase;
	}
	plan.end_session = true;
	return plan;
}

} // namespace vangers::core
