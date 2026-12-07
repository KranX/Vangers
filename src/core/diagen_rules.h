#ifndef VANGERS_CORE_DIAGEN_RULES_H
#define VANGERS_CORE_DIAGEN_RULES_H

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

} // namespace vangers::core

#endif // VANGERS_CORE_DIAGEN_RULES_H
