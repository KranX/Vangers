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

void check(const char *name, ItemPrice actual, ItemPrice expected) {
	if (actual.buy != expected.buy || actual.sell != expected.sell) {
		std::cerr << name << ": got (" << actual.buy << ", " << actual.sell << "), expected ("
				  << expected.buy << ", " << expected.sell << ")\n";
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

	// UVS prepare_list_for_ActInt at 956b2b1b. Prices truncate at each step,
	// not just when the completed row is displayed.
	const ItemPrice base{101, 51};
	check("low roll", shop_goods(base, 0), {95, 48});
	check("high roll", shop_goods(base, 10), {106, 53});
	check("roll before dominance", finalize_quote(shop_goods(base, 0), 25, false), {89, 53});
	check("negative dominance", finalize_quote(base, -50, false), {151, 25});
	check("lower limit", finalize_quote(base, -125, false), {202, 1});
	check("odd spread", finalize_quote({101, 50}, 120, false), {76, 75});
	check("negative odd spread", finalize_quote({101, 120}, 100, false), {110, 110});
	check("zero dominance still caps resale", finalize_quote({101, 120}, 0, false), {101, 101});
	check("both prices zero", finalize_quote({0, 0}, 0, false), {1, 1});
	check("disabled shop", finalize_quote(base, 0, true), {0, 0});

	const auto at_destination = [](unsigned age, int dominance = 0) {
		return finalize_quote({202, destination_resale(51, age)}, dominance, false);
	};
	check("fresh", at_destination(0), {202, 102});
	check("one cycle", at_destination(1), {202, 51});
	check("two cycles", at_destination(2), {202, 25});
	check("decay before dominance", at_destination(2, 25), {180, 47});
	check("old cargo", at_destination(6), {202, 1});
	check("maximum saved age", at_destination(65535), {202, 1});
	check("producer low", {202, off_route_resale(51, 1)}, {202, 25});
	check("no producer", {202, off_route_resale(51, 2)}, {202, 51});
	check("producer high", {202, off_route_resale(51, 3)}, {202, 76});
	check("resale exceeds buy", finalize_quote({100, 200}, 50, false), {125, 125});
	check("zero resale after decay", finalize_quote({200, 0}, 100, false), {100, 100});
	check("task or network cargo", finalize_quote({0, 51}, std::nullopt, false), {1, 51});
	check("unresolved task", finalize_quote({100, 0}, std::nullopt, false), {100, 1});
	check("spoiled cargo", finalize_quote(base, 50, true), {0, 0});
	check("worthless cargo", finalize_quote(base, std::nullopt, true), {0, 0});
	return failures ? 1 : 0;
}
