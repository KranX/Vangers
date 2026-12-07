#ifndef VANGERS_CORE_DIAGEN_RULES_H
#define VANGERS_CORE_DIAGEN_RULES_H

#include <cstring>
#include <string>
#include <vector>

namespace vangers::core {

// DG_CELLSTATUS numeric values, kept equal to the legacy diagen header.
enum class DialogCellStatus {
	Empty = 0,
	Dormant = 1,
	Used = 2,
	Waiting = 3,
	Opened = 4,
	Exploded = 5,
	HalfLife = 6,
};

// dgQuery::getIndex. Solid queries select the first answer whose level equals
// the current reply level; progressive queries advance at most one answer per
// call. The returned value is the new dgQuery::lindex.
int SelectDialogAnswerIndex(
	bool solid,
	const int *levels,
	int nanswer,
	int reply_level,
	int lindex
);

// dgAtom::getVcode. Returns the first matching variant code, or 0 when the
// subject is absent. `comment` is only written when a variant matches.
int FindDialogVariantCode(
	const char *subject,
	const char *const *variants,
	const char *const *comments,
	const int *codes,
	int count,
	const char **comment
);

// dgRoom::locateActiveMolecule scan. Waiting accessible cells become opened;
// the first opened non-empty cell is activated and its index returned. The
// caller runs the cell command and sets the final repeatable/exploded status.
// Returns -1 when no cell is active. `is_accessible` is only called for
// waiting cells, `is_empty` only for opened candidates.
template <typename GetStatus, typename IsAccessible, typename IsEmpty, typename SetStatus>
int LocateActiveDialogCell(
	int count,
	GetStatus get_status,
	IsAccessible is_accessible,
	IsEmpty is_empty,
	SetStatus set_status,
	bool clear_status
) {
	for (int i = 0; i < count; ++i) {
		DialogCellStatus status = static_cast<DialogCellStatus>(get_status(i));
		if (status == DialogCellStatus::Waiting) {
			if (!is_accessible(i)) {
				continue;
			}
			status = DialogCellStatus::Opened;
			set_status(i, status);
		}
		if (status == DialogCellStatus::Opened) {
			if (is_empty(i) || clear_status) {
				continue;
			}
			return i;
		}
	}
	return -1;
}

// dgRoom::isEmptySession: whether any waiting accessible or opened non-empty
// cell is present. `is_accessible` is only called for waiting cells.
template <typename GetStatus, typename IsAccessible, typename IsEmpty>
bool HasActiveDialogCell(
	int count,
	GetStatus get_status,
	IsAccessible is_accessible,
	IsEmpty is_empty,
	bool clear_status
) {
	for (int i = 0; i < count; ++i) {
		const DialogCellStatus status = static_cast<DialogCellStatus>(get_status(i));
		if (status == DialogCellStatus::Waiting) {
			if (!is_accessible(i)) {
				continue;
			}
		} else if (status != DialogCellStatus::Opened) {
			continue;
		}
		if (!is_empty(i) && !clear_status) {
			return true;
		}
	}
	return false;
}

// dgRoom::nextState. A dormant cell becomes waiting; unless it waits for a
// command, its four orthogonally adjacent cells are activated recursively.
template <typename GetStatus, typename SetStatus, typename IsWaiting>
void ActivateDialogCell(
	int x,
	int y,
	int width,
	int height,
	GetStatus get_status,
	SetStatus set_status,
	IsWaiting is_waiting
) {
	if (x < 0 || x >= width || y < 0 || y >= height) {
		return;
	}
	if (static_cast<DialogCellStatus>(get_status(x, y)) != DialogCellStatus::Dormant) {
		return;
	}
	set_status(x, y, DialogCellStatus::Waiting);
	if (is_waiting(x, y)) {
		return;
	}
	ActivateDialogCell(x - 1, y, width, height, get_status, set_status, is_waiting);
	ActivateDialogCell(x + 1, y, width, height, get_status, set_status, is_waiting);
	ActivateDialogCell(x, y - 1, width, height, get_status, set_status, is_waiting);
	ActivateDialogCell(x, y + 1, width, height, get_status, set_status, is_waiting);
}

// dgRoom::endSession grid sweep. Opened/exploded cells become waiting again
// when looping, otherwise they activate their neighbours and become used;
// half-life cells become waiting. Other statuses are left unchanged.
template <typename GetStatus, typename SetStatus, typename IsLooping, typename IsWaiting>
void FinishDialogRoom(
	int width,
	int height,
	GetStatus get_status,
	SetStatus set_status,
	IsLooping is_looping,
	IsWaiting is_waiting
) {
	int index = 0;
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x, ++index) {
			const DialogCellStatus status = static_cast<DialogCellStatus>(get_status(x, y));
			if (status == DialogCellStatus::Opened || status == DialogCellStatus::Exploded) {
				if (is_looping(index)) {
					set_status(x, y, DialogCellStatus::Waiting);
				} else {
					ActivateDialogCell(x - 1, y, width, height, get_status, set_status, is_waiting);
					ActivateDialogCell(x + 1, y, width, height, get_status, set_status, is_waiting);
					ActivateDialogCell(x, y - 1, width, height, get_status, set_status, is_waiting);
					ActivateDialogCell(x, y + 1, width, height, get_status, set_status, is_waiting);
					set_status(x, y, DialogCellStatus::Used);
				}
			} else if (status == DialogCellStatus::HalfLife) {
				set_status(x, y, DialogCellStatus::Waiting);
			}
		}
	}
}

// dgMolecule::getPhrase variable expansion. Every "$(Name)" reference is
// replaced by the lookup value; unknown names are replaced by the name itself
// (legacy behaviour). A known value must be shorter than the variable name,
// mirroring the legacy in-place buffer check. Malformed references stop the
// expansion and set `malformed`.
struct DialogPhraseExpansion {
	std::string text;
	bool replaced = false;
	bool malformed = false;
	bool too_long = false;
};

template <typename Lookup>
DialogPhraseExpansion ExpandDialogPhrase(const std::string &phrase, Lookup lookup) {
	DialogPhraseExpansion result;
	result.text = phrase;
	for (;;) {
		const std::size_t marker = result.text.find('$');
		if (marker == std::string::npos) {
			break;
		}
		if (marker + 1 >= result.text.size() || result.text[marker + 1] != '(') {
			result.malformed = true;
			break;
		}
		const std::size_t close = result.text.find(')', marker + 2);
		if (close == std::string::npos) {
			result.malformed = true;
			break;
		}
		const std::string name = result.text.substr(marker + 2, close - (marker + 2));
		const char *value = lookup(name);
		std::string replacement;
		if (value == nullptr) {
			replacement = name;
		} else {
			if (std::strlen(value) >= name.size()) {
				result.too_long = true;
				break;
			}
			replacement = value;
		}
		result.text.replace(marker, close + 1 - marker, replacement);
		result.replaced = true;
	}
	return result;
}

// DiagenDispatcher special phrase requests and the selected data key.
enum class DialogSpecialRequest {
	Prefix,
	Postfix,
	Empty,
	End,
	Block,
	Out,
	Dead,
};

enum class DialogSpecialPhrase {
	None,
	Prefix,
	Postfix,
	Empty,
	End,
	EndEmpty,
	Block,
	Out,
	Dead,
	LastLetter,
};

struct DialogSpecialView {
	bool has_room = false;
	bool has_variant = false;
	bool clear_status = false;
	bool room_prefix_p = false;
	bool spummy_death = false;
};

DialogSpecialPhrase
SelectDialogSpecialPhrase(DialogSpecialRequest request, const DialogSpecialView &view);

// dgRoom::updateLevel bios mapping: 0..3 are the four status levels, other
// values leave the level unchanged (-1).
int DialogLevelForBios(int bios);

struct DialogSessionStart {
	int level = -1;
	bool solid_query = false;
	bool escave_empty = false;
};

// dgRoom::startSession: solid queries for bios 1, and V-rooms are empty unless
// the Boorawchick flag is set.
DialogSessionStart
PlanDialogSessionStart(int bios, bool room_starts_v, bool has_boorawchick);

enum class DialogAccessKind {
	Value,
	Open,
	Close,
	And,
	Or,
};

struct DialogAccessToken {
	DialogAccessKind kind = DialogAccessKind::Value;
	bool value = false;
};

// dgCell::isACCESS/expressACCESS boolean composition. Atoms are evaluated by
// the caller before this function; `error` is set for malformed expressions.
// Returns -1 for an empty program and 0/1 otherwise.
int EvaluateDialogAccess(
	const std::vector<DialogAccessToken> &tokens,
	std::string *error
);

// Dialog CYCLE_EXIST: a known world needs escaves and an available stage.
bool DialogCycleExists(bool has_escaves, bool stage_unavailable);

// Dialog command effects: promotion increments a status; degradation lowers a
// positive status, applies a luck penalty and clears the ker/pip game results.
int PromoteDialogStatus(int status);

struct DialogDegrade {
	int status = 0;
	int luck_delta = 0;
	bool reset_game_results = true;
};

DialogDegrade DegradeDialogStatus(int status);

// MAKE_WEEZYK sets zStatus to 2, REGISTER_WEEZYK to 1.
int DialogWeezykStatus(bool make);

// ELR_WAITING_DECREASE: RACE_WAIT = 5 * RACE_WAIT / 6.
int ScaleDialogRaceWait(int wait);

// Credit gifts/penalties clamp at zero; ZERO_CASH caps the balance.
int ApplyDialogCreditDelta(int credits, int delta);
int CapDialogCredits(int credits, int cap);

int IncreaseFuryLevel(int level);
int DecreaseFuryLevel(int level);

} // namespace vangers::core

#endif // VANGERS_CORE_DIAGEN_RULES_H
