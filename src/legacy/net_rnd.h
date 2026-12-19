#ifndef VANGERS_LEGACY_NET_RND_H
#define VANGERS_LEGACY_NET_RND_H

// Deterministic network RNG type shared by legacy network state and protocol
// helpers. Kept outside network.h so the legacy state container does not need
// to include the whole network API.
struct NetRndType {
	unsigned NetRndVal;
	void Init(unsigned d) {
		NetRndVal = d;
	}
	NetRndType() {
		NetRndVal = 0;
	}
	inline unsigned Get(unsigned m) {
		NetRndVal ^= NetRndVal >> 3;
		NetRndVal ^= NetRndVal << 28;
		NetRndVal &= 0x7FFFFFFF;
		if (!m)
			return 0;
		return NetRndVal % m;
	};
};

#endif // VANGERS_LEGACY_NET_RND_H
