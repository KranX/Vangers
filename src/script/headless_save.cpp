#include "headless_save.h"

#include "headless_world.h"
#include "script_engine.h"

#include <cstdint>
#include <cstring>

namespace vangers::script {
namespace {

constexpr std::uint32_t kHeadlessBundleVersion = 2;

void AppendU32(std::string &data, std::uint32_t value) {
	for (int i = 0; i < 4; ++i) {
		data.push_back(static_cast<char>((value >> (8 * i)) & 0xFFu));
	}
}

bool ReadU32(std::string_view data, std::size_t *offset, std::uint32_t *value) {
	if (*offset > data.size() || data.size() - *offset < 4) {
		return false;
	}
	std::uint32_t result = 0;
	for (int i = 0; i < 4; ++i) {
		result |= static_cast<std::uint32_t>(static_cast<unsigned char>(data[*offset + i]))
				  << (8 * i);
	}
	*offset += 4;
	*value = result;
	return true;
}

bool ReadSection(
	std::string_view data,
	std::size_t *offset,
	std::string_view *section,
	std::string *error
) {
	std::uint32_t size = 0;
	if (!ReadU32(data, offset, &size) || size > data.size() - *offset) {
		if (error != nullptr) {
			*error = "headless state is truncated";
		}
		return false;
	}
	*section = data.substr(*offset, size);
	*offset += size;
	return true;
}

void AppendSection(std::string &data, std::string_view section) {
	AppendU32(data, static_cast<std::uint32_t>(section.size()));
	data.append(section.data(), section.size());
}

} // namespace

bool SaveHeadlessState(
	HeadlessWorld &world,
	ScriptEngine &engine,
	std::string *data,
	std::string *error
) {
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "headless state output is null";
		}
		return false;
	}

	std::string world_state;
	std::string script_state;
	std::string rng_state;
	std::string runtime_state;
	std::string metadata;
	if (!world.Save(&world_state, error) || !engine.SaveState(&script_state, error) ||
		!engine.SaveRandomStreams(&rng_state, error) ||
		!engine.SaveRuntimeState(&runtime_state, error) ||
		!engine.SaveReplayMetadata(&metadata, error)) {
		return false;
	}

	data->clear();
	data->append("VHLS", 4);
	AppendU32(*data, kHeadlessBundleVersion);
	AppendSection(*data, world_state);
	AppendSection(*data, script_state);
	AppendSection(*data, rng_state);
	AppendSection(*data, runtime_state);
	AppendSection(*data, metadata);
	return true;
}

bool LoadHeadlessState(
	HeadlessWorld &world,
	ScriptEngine &engine,
	std::string_view data,
	std::string *error
) {
	if (data.size() < 8 || std::memcmp(data.data(), "VHLS", 4) != 0) {
		if (error != nullptr) {
			*error = "headless state has an unknown magic";
		}
		return false;
	}
	std::size_t offset = 4;
	std::uint32_t version = 0;
	if (!ReadU32(data, &offset, &version) ||
		(version != 1 && version != kHeadlessBundleVersion)) {
		if (error != nullptr) {
			*error = "headless state has an unsupported version";
		}
		return false;
	}

	std::string_view world_state;
	std::string_view script_state;
	std::string_view rng_state;
	if (!ReadSection(data, &offset, &world_state, error) ||
		!ReadSection(data, &offset, &script_state, error) ||
		!ReadSection(data, &offset, &rng_state, error)) {
		return false;
	}
	std::string_view runtime_state;
	if (offset < data.size() && !ReadSection(data, &offset, &runtime_state, error)) {
		return false;
	}
	std::string_view metadata;
	if (offset < data.size() && !ReadSection(data, &offset, &metadata, error)) {
		return false;
	}
	if (offset != data.size()) {
		if (error != nullptr) {
			*error = "headless state has trailing data";
		}
		return false;
	}

	if (!world.Load(world_state, error) || !engine.LoadState(script_state, error) ||
		!engine.LoadRandomStreams(rng_state, error)) {
		return false;
	}
	if (!runtime_state.empty() && !engine.LoadRuntimeState(runtime_state, error)) {
		return false;
	}
	if (!metadata.empty()) {
		ReplayMetadata parsed;
		if (!engine.LoadReplayMetadata(metadata, &parsed, error)) {
			return false;
		}
		if (parsed.api_version != ScriptEngine::kApiVersion) {
			if (error != nullptr) {
				*error = "headless state requires a different scripting API";
			}
			return false;
		}
	}
	return true;
}

} // namespace vangers::script
