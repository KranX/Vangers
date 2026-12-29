#pragma once

#include <cstdint>

namespace xt {

// Divide a fixed logic tick into presentations. All deadlines are relative to
// the tick boundary, so rounding and time spent rendering don't accumulate.
class FrameCadence {
	std::uint64_t start;
	const std::uint64_t interval;
	const unsigned frames;
	unsigned next = 1;

	std::uint64_t deadline() const {
		return start + interval * next / frames;
	}

  public:
	FrameCadence(std::uint64_t now, std::uint64_t tick_ms, unsigned presentations)
		: start(now), interval(tick_ms), frames(presentations) {}

	std::uint32_t delay(std::uint64_t now) const {
		return now < deadline() ? static_cast<std::uint32_t>(deadline() - now) : 0;
	}

	// Sample again after sleeping. Present once, skipping missed slots, and
	// return true if the next logic tick is due. Never replay a backlog of ticks.
	bool advance(std::uint64_t now) {
		const auto end = start + interval;
		if (now >= end) {
			start = now >= end + interval ? now : end;
			next = 1;
		}
		while (next < frames && deadline() <= now)
			++next;
		return now >= end;
	}
};

} // namespace xt
