#include "shop_rules.h"

namespace vangers::core {

int PoponkaQuantity(int poponka_max) {
	return poponka_max > 0 ? poponka_max - 1 : 0;
}

int NextPoponkaIndex(int index, int skip, int poponka_max) {
	if (poponka_max <= 0) {
		return 0;
	}
	++index;
	if (index == skip) {
		++index;
	}
	if (index >= poponka_max) {
		index = 0;
	}
	return index;
}

} // namespace vangers::core
