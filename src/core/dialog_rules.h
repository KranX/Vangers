#ifndef VANGERS_CORE_DIALOG_RULES_H
#define VANGERS_CORE_DIALOG_RULES_H

namespace vangers::core {

enum class CompareOp {
	Equal,
	GreaterEqual,
	Greater,
	LessEqual,
	Less,
};

// Parses the diagen operator strings "==", ">=", ">", "<=" and "<".
bool ParseCompareOp(const char *text, CompareOp *op);

bool CompareInts(CompareOp op, int a, int b);

} // namespace vangers::core

#endif // VANGERS_CORE_DIALOG_RULES_H
