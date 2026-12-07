#include "diagen_rules.h"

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

} // namespace vangers::core
