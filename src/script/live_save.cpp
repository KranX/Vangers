#include "live_save.h"

namespace vangers::script {
namespace {

void AppendU32(std::string &data, std::uint32_t value) {
	for (int i = 0; i < 4; ++i) {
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

} // namespace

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
