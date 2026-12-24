#pragma once

#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace test {
inline void check(bool ok, const char *message) {
	if (!ok)
		throw std::runtime_error(message);
}

// Standalone tests without an exception handler must report an ordinary failure.
namespace fatal {
inline void check(bool ok, const char *message) {
	if (!ok) {
		std::cerr << message << '\n';
		std::exit(1);
	}
}
} // namespace fatal
} // namespace test
