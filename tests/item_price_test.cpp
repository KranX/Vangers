#include "uvs/item_price.h"

#include <iostream>

using namespace vangers::trade;

namespace {

int failures = 0;

void check_resale(int base, unsigned age, int expected) {
	const int actual = destination_resale(base, age);
	if (actual != expected) {
		std::cerr << "base " << base << ", age " << age << ": got " << actual << ", expected "
				  << expected << '\n';
		++failures;
	}
}

} // namespace

int main() {
	check_resale(51, 0, 102);
	check_resale(51, 1, 51);
	check_resale(51, 2, 25);
	check_resale(1 << 30, 31, 1);
	check_resale(1 << 30, 32, 0);
	check_resale(51, 33, 0);
	check_resale(51, 65535, 0);
	return failures ? 1 : 0;
}
