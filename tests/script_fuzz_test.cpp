#include "script/command_buffer.h"
#include "script/entity_handle.h"
#include "script/script_engine.h"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

std::uint32_t Next(std::uint32_t &state) {
	state = state * 1664525u + 1013904223u;
	return state;
}

void FuzzHandles() {
	vangers::script::HandleRegistry registry;
	std::vector<vangers::script::EntityHandle> all;
	std::uint32_t state = 0x51A7E123u;

	for (int step = 0; step < 5000; ++step) {
		const std::uint32_t roll = Next(state) % 100;
		if (roll < 50 || all.empty()) {
			const vangers::script::EntityHandle handle = registry.Create();
			Check(handle.IsValid(), "handle create is valid");
			Check(registry.Alive(handle), "created handle is alive");
			all.push_back(handle);
		} else if (roll < 80) {
			const std::size_t index = Next(state) % all.size();
			const vangers::script::EntityHandle handle = all[index];
			const bool was_alive = registry.Alive(handle);
			const bool destroyed = registry.Destroy(handle);
			Check(destroyed == was_alive, "destroy result matches alive state");
			Check(!registry.Alive(handle), "destroyed handle is dead");
			Check(!registry.Destroy(handle), "destroy twice fails");
		} else if (roll < 96) {
			const std::size_t index = Next(state) % all.size();
			const vangers::script::EntityHandle handle = all[index];
			const bool restored = registry.Restore(handle);
			if (restored) {
				Check(registry.Alive(handle), "restored handle is alive");
			}
		} else {
			registry.Clear();
			all.clear();
			Check(registry.AliveCount() == 0, "handle clear empties registry");
		}
	}

	const vangers::script::EntityHandle invalid;
	Check(!registry.Restore(invalid), "invalid handle cannot be restored");
	Check(!registry.Destroy(invalid), "invalid handle cannot be destroyed");

	registry.Clear();
	all.clear();
	for (int i = 0; i < 10; ++i) {
		all.push_back(registry.Create());
	}
	Check(registry.AliveCount() == 10, "ten handles are alive");
	for (int i = 0; i < 3; ++i) {
		Check(registry.Destroy(all[static_cast<std::size_t>(i)]), "destroy counted handle");
	}
	Check(registry.AliveCount() == 7, "destroyed handles leave the count");
	registry.Clear();
	Check(registry.AliveCount() == 0, "handle clear empties registry");
}

void FuzzCommandBuffer() {
	vangers::script::CommandBuffer<int> buffer;
	std::uint32_t state = 0xC0FFEE11u;
	std::size_t expected = 0;

	for (int step = 0; step < 2000; ++step) {
		switch (Next(state) % 3) {
		case 0:
			buffer.Push(static_cast<int>(Next(state)));
			++expected;
			break;
		case 1: {
			const auto taken = buffer.Take();
			Check(taken.size() == expected, "command take size");
			expected = 0;
			Check(buffer.Empty(), "command buffer empty after take");
			break;
		}
		default:
			buffer.Clear();
			expected = 0;
			break;
		}
		Check(buffer.Size() == expected, "command buffer size");
	}
}

void FuzzSaveState() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize save fuzz engine", error);
	Check(
		engine.LoadString(
			"for i = 1, 32 do vangers.save.set('k' .. i, {"
			"value = i, name = string.rep('x', i), flag = (i % 2 == 0)}) end",
			"seed save fuzz",
			&error
		),
		"seed save fuzz state",
		error
	);

	std::string valid;
	Check(engine.SaveState(&valid, &error), "save fuzz baseline", error);
	Check(!valid.empty(), "save fuzz baseline is not empty");

	std::uint32_t state = 0xBADF00D5u;
	for (int iteration = 0; iteration < 500; ++iteration) {
		std::string mutated = valid;
		const int flips = 1 + static_cast<int>(Next(state) % 4);
		for (int flip = 0; flip < flips && !mutated.empty(); ++flip) {
			const std::size_t index = Next(state) % mutated.size();
			mutated[index] = static_cast<char>(Next(state) & 0xFF);
		}

		ScriptEngine probe;
		std::string probe_error;
		if (!probe.Initialize(&probe_error)) {
			Check(false, "initialize probe engine", probe_error);
			continue;
		}
		const bool loaded = probe.LoadState(mutated, &probe_error);
		if (loaded) {
			std::string resaved;
			std::string resave_error;
			Check(
				probe.SaveState(&resaved, &resave_error), "mutated save can resave", resave_error
			);
			Check(!resaved.empty(), "mutated save resave is not empty");
		} else {
			Check(!probe_error.empty(), "mutated save reports an error");
		}
	}

	for (int length = 0; length < 128; ++length) {
		std::string junk;
		junk.resize(static_cast<std::size_t>(length));
		for (char &value : junk) {
			value = static_cast<char>(Next(state) & 0xFF);
		}
		ScriptEngine probe;
		std::string probe_error;
		Check(probe.Initialize(&probe_error), "initialize junk engine", probe_error);
		probe.LoadState(junk, &probe_error);
	}
}

} // namespace

int main() {
	FuzzHandles();
	FuzzCommandBuffer();
	FuzzSaveState();
	return failures == 0 ? 0 : 1;
}
