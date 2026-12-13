#include "network_mod_manifest.h"

#include <algorithm>
#include <limits>

namespace vangers::network {

namespace {

constexpr std::uint64_t kFnvOffset = 0xcbf29ce484222325ull;
constexpr std::uint64_t kFnvPrime = 0x100000001b3ull;

void HashBytes(std::uint64_t *hash, const std::uint8_t *data, std::size_t size) {
	for (std::size_t i = 0; i < size; ++i) {
		*hash ^= static_cast<std::uint64_t>(data[i]);
		*hash *= kFnvPrime;
	}
}

void HashU8(std::uint64_t *hash, std::uint8_t value) {
	HashBytes(hash, &value, 1);
}

void HashU16(std::uint64_t *hash, std::uint16_t value) {
	const std::uint8_t bytes[2] = {
		static_cast<std::uint8_t>(value & 0xff),
		static_cast<std::uint8_t>((value >> 8) & 0xff),
	};
	HashBytes(hash, bytes, sizeof(bytes));
}

void HashU64(std::uint64_t *hash, std::uint64_t value) {
	std::uint8_t bytes[8];
	for (int i = 0; i < 8; ++i) {
		bytes[i] = static_cast<std::uint8_t>((value >> (i * 8)) & 0xff);
	}
	HashBytes(hash, bytes, sizeof(bytes));
}

void AppendU16(std::vector<std::uint8_t> *out, std::uint16_t value) {
	out->push_back(static_cast<std::uint8_t>(value & 0xff));
	out->push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
}

void AppendU32(std::vector<std::uint8_t> *out, std::uint32_t value) {
	for (int i = 0; i < 4; ++i) {
		out->push_back(static_cast<std::uint8_t>((value >> (i * 8)) & 0xff));
	}
}

void AppendU64(std::vector<std::uint8_t> *out, std::uint64_t value) {
	for (int i = 0; i < 8; ++i) {
		out->push_back(static_cast<std::uint8_t>((value >> (i * 8)) & 0xff));
	}
}

struct Cursor {
	const std::uint8_t *data = nullptr;
	std::size_t size = 0;
	std::size_t offset = 0;

	bool ReadU8(std::uint8_t *value) {
		if (offset + 1 > size) {
			return false;
		}
		*value = data[offset++];
		return true;
	}

	bool ReadU16(std::uint16_t *value) {
		if (offset + 2 > size) {
			return false;
		}
		*value = static_cast<std::uint16_t>(data[offset]) |
				 (static_cast<std::uint16_t>(data[offset + 1]) << 8);
		offset += 2;
		return true;
	}

	bool ReadU32(std::uint32_t *value) {
		if (offset + 4 > size) {
			return false;
		}
		*value = 0;
		for (int i = 0; i < 4; ++i) {
			*value |= static_cast<std::uint32_t>(data[offset + i]) << (i * 8);
		}
		offset += 4;
		return true;
	}

	bool ReadU64(std::uint64_t *value) {
		if (offset + 8 > size) {
			return false;
		}
		*value = 0;
		for (int i = 0; i < 8; ++i) {
			*value |= static_cast<std::uint64_t>(data[offset + i]) << (i * 8);
		}
		offset += 8;
		return true;
	}

	bool ReadBytes(std::size_t length, std::string *value) {
		if (offset + length > size) {
			return false;
		}
		value->assign(reinterpret_cast<const char *>(data + offset), length);
		offset += length;
		return true;
	}
};

} // namespace

std::uint64_t ComputeNetworkModHash(std::vector<NetworkModEntry> entries) {
	std::sort(
		entries.begin(), entries.end(), [](const NetworkModEntry &a, const NetworkModEntry &b) {
			if (a.name != b.name) {
				return a.name < b.name;
			}
			return a.version < b.version;
		}
	);

	std::uint64_t hash = kFnvOffset;
	for (const NetworkModEntry &entry : entries) {
		HashU16(&hash, static_cast<std::uint16_t>(entry.name.size()));
		HashBytes(
			&hash, reinterpret_cast<const std::uint8_t *>(entry.name.data()), entry.name.size()
		);
		HashU16(&hash, static_cast<std::uint16_t>(entry.version.size()));
		HashBytes(
			&hash,
			reinterpret_cast<const std::uint8_t *>(entry.version.data()),
			entry.version.size()
		);
		HashU64(&hash, entry.content_hash);
		HashU8(&hash, entry.flags);
	}
	return hash;
}

void FinalizeNetworkModManifest(NetworkModManifest *manifest) {
	if (manifest == nullptr) {
		return;
	}
	std::sort(
		manifest->entries.begin(),
		manifest->entries.end(),
		[](const NetworkModEntry &a, const NetworkModEntry &b) {
			if (a.name != b.name) {
				return a.name < b.name;
			}
			return a.version < b.version;
		}
	);
	manifest->hash = ComputeNetworkModHash(manifest->entries);
}

bool SameNetworkModContent(const NetworkModManifest &a, const NetworkModManifest &b) {
	return a.hash == b.hash && a.entries.size() == b.entries.size() &&
		   std::equal(
			   a.entries.begin(),
			   a.entries.end(),
			   b.entries.begin(),
			   [](const NetworkModEntry &left, const NetworkModEntry &right) {
				   return left.name == right.name && left.version == right.version &&
						  left.content_hash == right.content_hash && left.flags == right.flags;
			   }
		   );
}

std::vector<std::uint8_t> SerializeNetworkModManifest(const NetworkModManifest &manifest) {
	if (manifest.entries.size() > kMaxModManifestEntries) {
		return {};
	}
	for (const NetworkModEntry &entry : manifest.entries) {
		if (entry.name.size() > kMaxModNameBytes || entry.version.size() > kMaxModVersionBytes) {
			return {};
		}
	}

	NetworkModManifest sorted = manifest;
	FinalizeNetworkModManifest(&sorted);

	std::vector<std::uint8_t> out;
	out.reserve(2 + 4 + 2 + 8 + sorted.entries.size() * 64);
	AppendU16(&out, kModManifestVersion);
	AppendU32(&out, sorted.game_id);
	AppendU16(&out, static_cast<std::uint16_t>(sorted.entries.size()));
	AppendU64(&out, sorted.hash);
	for (const NetworkModEntry &entry : sorted.entries) {
		AppendU16(&out, static_cast<std::uint16_t>(entry.name.size()));
		out.insert(out.end(), entry.name.begin(), entry.name.end());
		AppendU16(&out, static_cast<std::uint16_t>(entry.version.size()));
		out.insert(out.end(), entry.version.begin(), entry.version.end());
		AppendU64(&out, entry.content_hash);
		out.push_back(entry.flags);
	}
	return out;
}

bool ParseNetworkModManifest(
	const std::uint8_t *data,
	std::size_t size,
	NetworkModManifest *manifest,
	std::string *error
) {
	if (manifest == nullptr) {
		if (error != nullptr) {
			*error = "manifest destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	std::uint16_t version = 0;
	std::uint32_t game_id = 0;
	std::uint16_t count = 0;
	std::uint64_t declared_hash = 0;
	if (!cursor.ReadU16(&version) || !cursor.ReadU32(&game_id) || !cursor.ReadU16(&count) ||
		!cursor.ReadU64(&declared_hash)) {
		if (error != nullptr) {
			*error = "manifest payload is too small";
		}
		return false;
	}
	if (version != kModManifestVersion) {
		if (error != nullptr) {
			*error = "unsupported manifest version";
		}
		return false;
	}
	if (count > kMaxModManifestEntries) {
		if (error != nullptr) {
			*error = "manifest has too many entries";
		}
		return false;
	}

	NetworkModManifest parsed;
	parsed.game_id = game_id;
	parsed.entries.reserve(count);
	for (std::uint16_t index = 0; index < count; ++index) {
		std::uint16_t name_size = 0;
		std::uint16_t version_size = 0;
		NetworkModEntry entry;
		if (!cursor.ReadU16(&name_size) || name_size > kMaxModNameBytes ||
			!cursor.ReadBytes(name_size, &entry.name)) {
			if (error != nullptr) {
				*error = "manifest entry name is malformed";
			}
			return false;
		}
		if (!cursor.ReadU16(&version_size) || version_size > kMaxModVersionBytes ||
			!cursor.ReadBytes(version_size, &entry.version)) {
			if (error != nullptr) {
				*error = "manifest entry version is malformed";
			}
			return false;
		}
		if (!cursor.ReadU64(&entry.content_hash) || !cursor.ReadU8(&entry.flags)) {
			if (error != nullptr) {
				*error = "manifest entry is truncated";
			}
			return false;
		}
		parsed.entries.push_back(std::move(entry));
	}
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "manifest has trailing bytes";
		}
		return false;
	}

	FinalizeNetworkModManifest(&parsed);
	if (parsed.hash != declared_hash) {
		if (error != nullptr) {
			*error = "manifest aggregate hash mismatch";
		}
		return false;
	}
	*manifest = std::move(parsed);
	return true;
}

bool ParseNetworkModManifestAck(
	const std::uint8_t *data,
	std::size_t size,
	NetworkModManifestAck *ack,
	std::string *error
) {
	if (ack == nullptr || data == nullptr || size != 14) {
		if (error != nullptr) {
			*error = "manifest ack has invalid size";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkModManifestAck parsed;
	if (!cursor.ReadU8(&parsed.status) || !cursor.ReadU32(&parsed.game_id) ||
		!cursor.ReadU64(&parsed.expected_hash) || !cursor.ReadU8(&parsed.reason)) {
		if (error != nullptr) {
			*error = "manifest ack is truncated";
		}
		return false;
	}
	*ack = parsed;
	return true;
}

} // namespace vangers::network
