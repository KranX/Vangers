#ifndef VANGERS_CORE_DIALOG_RULES_H
#define VANGERS_CORE_DIALOG_RULES_H

#include <string>
#include <vector>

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

// One dispatcher turn: current molecule phrase/mood/variants, then advance to
// the next molecule. When the room has no phrase left, the empty-molecule
// phrase ends the session.
struct DialogMoleculeState {
	bool has_phrase = false;
	std::string phrase;
	int mood = 0;
	bool has_variants = false;
};

struct DialogTurnInput {
	bool event_out = false;
	std::vector<DialogMoleculeState> molecules;
	int next_index = 0;
	bool has_end_phrase = false;
	std::string end_phrase;
};

struct DialogTurnPlan {
	bool has_phrase = false;
	std::string phrase;
	int mood = 0;
	bool has_variants = false;
	bool end_session = false;
	int next_index = 0;
};

DialogTurnPlan PlanDialogTurn(const DialogTurnInput &input);

} // namespace vangers::core

#endif // VANGERS_CORE_DIALOG_RULES_H
