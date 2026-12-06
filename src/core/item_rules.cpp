#include "item_rules.h"

namespace vangers::core {

bool TickItemTimer(int &time) {
	if (time > 0) {
		--time;
	}
	return time <= 0;
}

int HalveScale(int original_scale_size) {
	return original_scale_size / 2;
}

} // namespace vangers::core
