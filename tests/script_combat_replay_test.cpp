#include "core/combat_rules.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <cstdint>
#include <iostream>
#include <string>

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

bool Eval(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double *value,
	std::string *error
) {
	if (!engine.EvaluateNumber(expression, value, error)) {
		Check(false, "evaluate " + expression, *error);
		return false;
	}
	return true;
}

struct Fighter {
	int armor = 0;
	int energy = 0;
	int power = 0;
	int original_scale = 0;
	int scale = 0;
};

void Tick(Fighter &a, Fighter &b) {
	const vangers::core::DamageResult damage_to_b = vangers::core::ApplyBulletDamage(
		b.armor,
		b.energy,
		a.power,
		a.original_scale,
		a.scale,
		true
	);
	const vangers::core::DamageResult damage_to_a = vangers::core::ApplyBulletDamage(
		a.armor,
		a.energy,
		b.power,
		b.original_scale,
		b.scale,
		true
	);
	a.armor = damage_to_a.armor;
	a.energy = damage_to_a.energy;
	b.armor = damage_to_b.armor;
	b.energy = damage_to_b.energy;
}

std::uint64_t HashState(std::uint64_t hash, const Fighter &a, const Fighter &b) {
	const std::uint32_t values[] = {
		static_cast<std::uint32_t>(a.armor),
		static_cast<std::uint32_t>(a.energy),
		static_cast<std::uint32_t>(b.armor),
		static_cast<std::uint32_t>(b.energy),
	};
	for (std::uint32_t value : values) {
		hash ^= value;
		hash *= 1099511628211ull;
	}
	return hash;
}

std::uint64_t RunCpp(Fighter a, Fighter b, int ticks) {
	std::uint64_t hash = 1469598103934665603ull;
	for (int i = 0; i < ticks; ++i) {
		Tick(a, b);
		hash = HashState(hash, a, b);
	}
	return hash;
}

bool ReadLuaFighter(vangers::script::ScriptEngine &engine, Fighter *a, Fighter *b, std::string *error) {
	double aa = 0;
	double ae = 0;
	double ba = 0;
	double be = 0;
	if (!Eval(engine, "combat_a_armor", &aa, error) ||
		!Eval(engine, "combat_a_energy", &ae, error) ||
		!Eval(engine, "combat_b_armor", &ba, error) ||
		!Eval(engine, "combat_b_energy", &be, error)) {
		return false;
	}
	a->armor = static_cast<int>(aa);
	a->energy = static_cast<int>(ae);
	b->armor = static_cast<int>(ba);
	b->energy = static_cast<int>(be);
	return true;
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/weapons.lua", &error), "load weapon rules", error);
	Check(
		engine.LoadString(
			"function combat_reset() "
			"combat_a_armor = 1000 combat_a_energy = 500 "
			"combat_a_power = 40 combat_a_original = 100 combat_a_scale = 50 "
			"combat_b_armor = 800 combat_b_energy = 300 "
			"combat_b_power = 30 combat_b_original = 100 combat_b_scale = 50 "
			"end "
			"function combat_tick() "
			"local aa, ae = vangers.rules.weapons.bullet("
			"combat_a_armor, combat_a_energy, combat_b_power, "
			"combat_b_original, combat_b_scale, true) "
			"local ba, be = vangers.rules.weapons.bullet("
			"combat_b_armor, combat_b_energy, combat_a_power, "
			"combat_a_original, combat_a_scale, true) "
			"combat_a_armor = aa combat_a_energy = ae "
			"combat_b_armor = ba combat_b_energy = be "
			"end",
			"combat replay wrappers",
			&error
		),
		"define combat replay wrappers",
		error
	);

	const Fighter initial_a{1000, 500, 40, 100, 50};
	const Fighter initial_b{800, 300, 30, 100, 50};

	std::uint64_t cpp_hash = 1469598103934665603ull;
	std::uint64_t lua_hash = 1469598103934665603ull;
	Fighter cpp_a = initial_a;
	Fighter cpp_b = initial_b;
	Fighter lua_a = initial_a;
	Fighter lua_b = initial_b;

	Check(
		engine.LoadString("combat_reset()", "combat reset", &error),
		"reset lua combat",
		error
	);

	for (int tick = 0; tick < 8; ++tick) {
		Tick(cpp_a, cpp_b);
		cpp_hash = HashState(cpp_hash, cpp_a, cpp_b);

		Check(
			engine.LoadString("combat_tick()", "combat tick", &error),
			"lua combat tick",
			error
		);
		if (!ReadLuaFighter(engine, &lua_a, &lua_b, &error)) {
			break;
		}
		lua_hash = HashState(lua_hash, lua_a, lua_b);

		Check(
			cpp_a.armor == lua_a.armor && cpp_a.energy == lua_a.energy &&
				cpp_b.armor == lua_b.armor && cpp_b.energy == lua_b.energy,
			"combat replay state tick " + std::to_string(tick + 1)
		);
	}

	Check(cpp_hash == lua_hash, "combat replay hash matches Lua");

	Check(cpp_a.armor == 540, "golden a armor");
	Check(cpp_a.energy == 0, "golden a energy");
	Check(cpp_b.armor == 0, "golden b armor");
	Check(cpp_b.energy == 0, "golden b energy");

	const std::uint64_t replay_hash = RunCpp(initial_a, initial_b, 8);
	Check(replay_hash == cpp_hash, "cpp combat replay is deterministic");

	Check(
		engine.LoadString("combat_reset()", "combat reset 2", &error),
		"reset lua combat again",
		error
	);
	std::uint64_t second_lua_hash = 1469598103934665603ull;
	for (int tick = 0; tick < 8; ++tick) {
		Check(
			engine.LoadString("combat_tick()", "combat tick 2", &error),
			"lua combat tick again",
			error
		);
		if (!ReadLuaFighter(engine, &lua_a, &lua_b, &error)) {
			break;
		}
		second_lua_hash = HashState(second_lua_hash, lua_a, lua_b);
	}
	Check(second_lua_hash == cpp_hash, "lua combat replay is deterministic");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
