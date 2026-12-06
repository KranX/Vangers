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

// diagen Q::SUCCESS/Q::FIASCO luck checks. The legacy realRND(n) yields
// [0, n), so success is roll100 < luck and fiasco is roll60 >= luck.
bool DialogSuccessValue(int roll100, int luck);
bool DialogFiascoValue(int roll60, int luck);

} // namespace vangers::core

#endif // VANGERS_CORE_DIALOG_RULES_H
