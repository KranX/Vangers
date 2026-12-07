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

} // namespace vangers::core
