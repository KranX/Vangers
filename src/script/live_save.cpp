#include "live_save.h"

namespace vangers::script {
namespace {

void AppendU32(std::string &data, std::uint32_t value) {
	for (int i = 0; i < 4; ++i) {
		data.push_back(static_cast<char>((value >> (8 * i)) & 0xFFu));
	}
}

void AppendU64(std::string &data, std::uint64_t value) {
	for (int i = 0; i < 8; ++i) {
		data.push_back(static_cast<char>((value >> (8 * i)) & 0xFFu));
	}
}

bool ReadU32(std::string_view data, std::size_t offset, std::uint32_t *value) {
	if (offset > data.size() || data.size() - offset < 4) {
		return false;
	}
	std::uint32_t result = 0;
	for (int i = 0; i < 4; ++i) {
		result |= static_cast<std::uint32_t>(
					  static_cast<unsigned char>(data[offset + i])
				  )
				  << (8 * i);
	}
	*value = result;
	return true;
}

bool ReadU64(std::string_view data, std::size_t offset, std::uint64_t *value) {
	if (offset > data.size() || data.size() - offset < 8) {
		return false;
	}
	std::uint64_t result = 0;
	for (int i = 0; i < 8; ++i) {
		result |= static_cast<std::uint64_t>(
					  static_cast<unsigned char>(data[offset + i])
				  )
				  << (8 * i);
	}
	*value = result;
	return true;
}

} // namespace

std::uint32_t PackListHash(const std::vector<std::string> &packs) {
	std::uint32_t hash = 2166136261u;
	auto mix = [&](unsigned char byte) {
		hash ^= byte;
		hash *= 16777619u;
	};
	const std::uint32_t count = static_cast<std::uint32_t>(packs.size());
	for (int byte = 0; byte < 4; ++byte) {
		mix(static_cast<unsigned char>((count >> (8 * byte)) & 0xFFu));
	}
	for (const std::string &pack : packs) {
		const std::uint32_t size = static_cast<std::uint32_t>(pack.size());
		for (int byte = 0; byte < 4; ++byte) {
			mix(static_cast<unsigned char>((size >> (8 * byte)) & 0xFFu));
		}
		for (char character : pack) {
			mix(static_cast<unsigned char>(character));
		}
	}
	return hash;
}

bool AppendLiveSaveFooter(
	const LiveSaveFooter &footer,
	std::string *data,
	std::string *error
) {
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "live save footer output is null";
		}
		return false;
	}
	data->append("VSP1", 4);
	AppendU32(*data, kLiveSaveFooterVersion);
	AppendU64(*data, footer.sim_hash);
	AppendU64(*data, footer.content_hash);
	AppendU32(*data, footer.pack_count);
	AppendU32(*data, footer.pack_hash);
	return true;
}

bool ReadLiveSaveFooter(
	std::string_view data,
	LiveSaveFooter *footer,
	bool *present,
	std::string *error
) {
	if (footer == nullptr || present == nullptr) {
		if (error != nullptr) {
			*error = "live save footer output is null";
		}
		return false;
	}
	*present = false;
	if (data.size() < kLiveSaveFooterSize) {
		return true;
	}
	const std::size_t offset = data.size() - kLiveSaveFooterSize;
	if (data.compare(offset, 4, "VSP1") != 0) {
		return true;
	}
	std::uint32_t version = 0;
	std::uint32_t pack_count = 0;
	std::uint32_t pack_hash = 0;
	if (!ReadU32(data, offset + 4, &version) ||
		!ReadU64(data, offset + 8, &footer->sim_hash) ||
		!ReadU64(data, offset + 16, &footer->content_hash) ||
		!ReadU32(data, offset + 24, &pack_count) ||
		!ReadU32(data, offset + 28, &pack_hash)) {
		if (error != nullptr) {
			*error = "live save footer is truncated";
		}
		return false;
	}
	if (version != kLiveSaveFooterVersion) {
		if (error != nullptr) {
			*error = "unsupported live save footer version";
		}
		return false;
	}
	footer->pack_count = pack_count;
	footer->pack_hash = pack_hash;
	*present = true;
	return true;
}

bool EncodeLiveSaveBlob(
	std::string_view state,
	std::string *blob,
	std::string *error
) {
	if (blob == nullptr) {
		if (error != nullptr) {
			*error = "live save output is null";
		}
		return false;
	}
	if (state.size() > kMaxLiveSaveState) {
		if (error != nullptr) {
			*error = "live scripting state is too large";
		}
		return false;
	}

	blob->clear();
	blob->append("VLS1", 4);
	AppendU32(*blob, kLiveSaveVersion);
	AppendU32(*blob, static_cast<std::uint32_t>(state.size()));
	blob->append(state.data(), state.size());
	return true;
}

bool DecodeLiveSaveBlob(
	std::string_view blob,
	std::string *state,
	std::string *error
) {
	if (state == nullptr) {
		if (error != nullptr) {
			*error = "live save state output is null";
		}
		return false;
	}
	if (blob.size() < 12 || blob.compare(0, 4, "VLS1") != 0) {
		if (error != nullptr) {
			*error = "not a live scripting save";
		}
		return false;
	}
	std::uint32_t version = 0;
	std::uint32_t size = 0;
	if (!ReadU32(blob, 4, &version) || !ReadU32(blob, 8, &size)) {
		if (error != nullptr) {
			*error = "live scripting save is truncated";
		}
		return false;
	}
	if (version != 1 && version != 2) {
		if (error != nullptr) {
			*error = "unsupported live scripting save version";
		}
		return false;
	}
	if (size > kMaxLiveSaveState || blob.size() != 12 + static_cast<std::size_t>(size)) {
		if (error != nullptr) {
			*error = "live scripting save has an invalid size";
		}
		return false;
	}
	state->assign(blob.data() + 12, size);
	return true;
}

} // namespace vangers::script
