#include "diagen_rules.h"

#include "gameplay_decisions.h"

#include <cstring>

namespace vangers::core {

int SelectDialogAnswerIndex(
	bool solid,
	const int *levels,
	int nanswer,
	int reply_level,
	int lindex
) {
	int n = lindex;
	if (solid) {
		for (int i = 0; i < nanswer; i++) {
			if (levels[i] == reply_level) {
				return i;
			}
		}
	} else {
		if (n + 1 < nanswer && levels[n + 1] <= reply_level) {
			return n + 1;
		}
	}
	return n;
}

int FindDialogVariantCode(
	const char *subject,
	const char *const *variants,
	const char *const *comments,
	const int *codes,
	int count,
	const char **comment
) {
	if (subject == nullptr) {
		return 0;
	}
	for (int i = 0; i < count; i++) {
		if (std::strcmp(variants[i], subject) == 0) {
			if (comment != nullptr) {
				*comment = comments[i];
			}
			return codes[i];
		}
	}
	return 0;
}

DialogSpecialPhrase
SelectDialogSpecialPhrase(DialogSpecialRequest request, const DialogSpecialView &view) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->select_dialog_special_phrase) {
		if (const auto phrase = decisions->select_dialog_special_phrase(request, view)) {
			return *phrase;
		}
	}
	if (!view.has_room) {
		return DialogSpecialPhrase::None;
	}
	switch (request) {
	case DialogSpecialRequest::Prefix:
		return view.has_variant ? DialogSpecialPhrase::None : DialogSpecialPhrase::Prefix;
	case DialogSpecialRequest::Postfix:
		return view.has_variant ? DialogSpecialPhrase::None : DialogSpecialPhrase::Postfix;
	case DialogSpecialRequest::Empty:
		return DialogSpecialPhrase::Empty;
	case DialogSpecialRequest::End:
		return view.clear_status ? DialogSpecialPhrase::EndEmpty : DialogSpecialPhrase::End;
	case DialogSpecialRequest::Block:
		return DialogSpecialPhrase::Block;
	case DialogSpecialRequest::Out:
		return DialogSpecialPhrase::Out;
	case DialogSpecialRequest::Dead:
		if (view.room_prefix_p && view.spummy_death) {
			return DialogSpecialPhrase::LastLetter;
		}
		return DialogSpecialPhrase::Dead;
	}
	return DialogSpecialPhrase::None;
}

int DialogLevelForBios(int bios) {
	return bios >= 0 && bios <= 3 ? bios : -1;
}

DialogSessionStart
PlanDialogSessionStart(int bios, bool room_starts_v, bool has_boorawchick) {
	DialogSessionStart plan;
	plan.level = DialogLevelForBios(bios);
	plan.solid_query = bios == 1;
	plan.escave_empty = room_starts_v && !has_boorawchick;
	return plan;
}

namespace {

bool EvaluateDialogAccessSub(
	const std::vector<DialogAccessToken> &tokens,
	std::size_t &index,
	int *result,
	std::string *error
) {
	if (index >= tokens.size()) {
		*error = "Expected ')' missing";
		return false;
	}
	// Legacy expressACCESS analyzes the first token of a group even when it is
	// a parenthesis or operator; analyzeACCESS reports it as an unknown query
	// and evaluates it as false.
	const DialogAccessToken &first = tokens[index];
	int value =
		first.kind == DialogAccessKind::Value && first.value ? 1 : 0;
	++index;
	bool logic_and = true;
	while (index < tokens.size()) {
		const DialogAccessToken &token = tokens[index];
		switch (token.kind) {
		case DialogAccessKind::Value: {
			const int next = token.value ? 1 : 0;
			value = logic_and ? (value && next) : (value || next);
			++index;
			break;
		}
		case DialogAccessKind::Open:
			*error = "Unexpected '('";
			return false;
		case DialogAccessKind::Close:
			++index;
			*result = value;
			return true;
		case DialogAccessKind::And:
			logic_and = true;
			++index;
			break;
		case DialogAccessKind::Or:
			logic_and = false;
			++index;
			break;
		}
	}
	*error = "Expected ')' missing";
	return false;
}

} // namespace

int EvaluateDialogAccess(
	const std::vector<DialogAccessToken> &tokens,
	std::string *error
) {
	if (error) {
		error->clear();
	}

	std::size_t index = 0;
	int result = -1;
	bool logic_and = true;
	while (index < tokens.size()) {
		const DialogAccessToken &token = tokens[index];
		if (token.kind == DialogAccessKind::Open) {
			++index;
			int nested = 0;
			if (!EvaluateDialogAccessSub(tokens, index, &nested, error)) {
				return 0;
			}
			if (result != -1) {
				result = logic_and ? (result && nested) : (result || nested);
			} else {
				result = nested;
			}
		} else if (token.kind == DialogAccessKind::And) {
			logic_and = true;
			++index;
		} else if (token.kind == DialogAccessKind::Or) {
			logic_and = false;
			++index;
		} else {
			const int next = token.value ? 1 : 0;
			if (result != -1) {
				result = logic_and ? (result && next) : (result || next);
			} else {
				result = next;
			}
			++index;
		}
	}
	return result;
}

bool DialogCycleExists(bool has_escaves, bool stage_unavailable) {
	return has_escaves && !stage_unavailable;
}

int PromoteDialogStatus(int status) {
	return status + 1;
}

DialogDegrade DegradeDialogStatus(int status) {
	DialogDegrade degrade;
	degrade.status = status;
	if (status != 0) {
		degrade.status = status - 1;
		degrade.luck_delta = -15;
	}
	return degrade;
}

int DialogWeezykStatus(bool make) {
	return make ? 2 : 1;
}

int ScaleDialogRaceWait(int wait) {
	return 5 * wait / 6;
}

int ApplyDialogCreditDelta(int credits, int delta) {
	const int result = credits + delta;
	return result < 0 ? 0 : result;
}

int CapDialogCredits(int credits, int cap) {
	return credits > cap ? cap : credits;
}

int IncreaseFuryLevel(int level) {
	return level + 1;
}

int DecreaseFuryLevel(int level) {
	return level > 0 ? level - 1 : level;
}

} // namespace vangers::core
