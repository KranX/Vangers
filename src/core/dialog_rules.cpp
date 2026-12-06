#include "dialog_rules.h"

#include <cstring>

namespace vangers::core {

bool ParseCompareOp(const char *text, CompareOp *op) {
	if (text == nullptr || op == nullptr) {
		return false;
	}
	if (std::strcmp(text, "==") == 0) {
		*op = CompareOp::Equal;
		return true;
	}
	if (std::strcmp(text, ">=") == 0) {
		*op = CompareOp::GreaterEqual;
		return true;
	}
	if (std::strcmp(text, ">") == 0) {
		*op = CompareOp::Greater;
		return true;
	}
	if (std::strcmp(text, "<=") == 0) {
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

} // namespace vangers::core
