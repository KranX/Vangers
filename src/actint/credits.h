
#include "../legacy/legacy_state.h"

inline int aciGetCurCredits(void) {
	int (&credits)[8] = vangers::legacy::credits();
	return credits[0] | (credits[1] << 4) | (credits[2] << 8) | (credits[3] << 12) |
		   (credits[4] << 16) | (credits[5] << 20) | (credits[6] << 24) | (credits[7] << 28);
};

inline void aciUpdateCurCredits(int val) {
	int (&credits)[8] = vangers::legacy::credits();
	credits[0] = val & 0x0F;
	credits[1] = (val >> 4) & 0x0F;
	credits[2] = (val >> 8) & 0x0F;
	credits[3] = (val >> 12) & 0x0F;
	credits[4] = (val >> 16) & 0x0F;
	credits[5] = (val >> 20) & 0x0F;
	credits[6] = (val >> 24) & 0x0F;
	credits[7] = (val >> 28) & 0x0F;
};
