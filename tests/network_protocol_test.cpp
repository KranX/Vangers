#include "network_protocol.h"

#include <iostream>

namespace {

int failures = 0;

void Check(bool condition, const char *name) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name << '\n';
}

} // namespace

int main() {
	static_assert(vangers::network::kProtocolVersion == 6, "protocol 6 is frozen");
	static_assert(vangers::network::kDefaultPort == 2197, "default port is frozen");

	Check(vangers::network::kProtocolVersion == 6, "client/server protocol six");
	Check(vangers::network::kDefaultPort == 2197, "default server port");
	return failures == 0 ? 0 : 1;
}
