// Deterministic dialog rule snapshot: a fixed LCG seed drives answer selection,
// variant lookup, phrase expansion and cell activation. The resulting text is
// hashed with FNV-1a in Lua so any ordering or localization drift changes the
// snapshot.

#include "script/script_engine.h"
#include "script/script_host.h"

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

const char *kScenario =
	"function diagen_snapshot_run() "
	"  local state = 1234567 "
	"  local function rnd(n) "
	"    state = (state * 1103515245 + 12345) % 2147483648 "
	"    return state % n "
	"  end "
	"  local diagen = vangers.dialogs.diagen "
	"  local levels = {0, 2, 1, 3, 0, 1} "
	"  local variants = {'subject0', 'subject1', 'subject2'} "
	"  local comments = {'alpha', 'beta', 'gamma'} "
	"  local codes = {11, 22, 33} "
	"  local out = {} "
	"  for step = 1, 24 do "
	"    local solid = rnd(4) == 0 "
	"    local level = rnd(4) "
	"    local lindex = rnd(6) "
	"    local index = diagen.answer_index(solid, levels, lindex, level) "
	"    local subject = 'subject' .. rnd(3) "
	"    local code, comment = diagen.variant_code(subject, variants, comments, codes) "
	"    local phrase = diagen.expand_phrase("
	"      '$(WORD)-$(NUM)-$(TAG)', "
	"      {WORD = 'ok', NUM = string.format('%02d', rnd(100)), TAG = 'z'} "
	"    ) "
	"    out[#out + 1] = index .. '/' .. code .. '/' .. comment .. '/' .. phrase.text "
	"  end "
	"  local flow = {} "
	"  for i = 1, 9 do "
	"    flow[i] = {status = 1, accessible = true, empty = false, "
	"      waiting = false, looping = false} "
	"  end "
	"  for step = 1, 6 do "
	"    local x = rnd(3) + 1 "
	"    local y = rnd(3) + 1 "
	"    diagen.activate_cell(flow, 3, 3, x, y) "
	"    local active = diagen.locate_cell(flow, false) "
	"    out[#out + 1] = 'cell:' .. x .. ',' .. y .. '=' .. active "
	"    if active >= 0 then "
	"      flow[active + 1].empty = true "
	"    end "
	"  end "
	"  out[#out + 1] = 'active:' .. "
	"    (diagen.has_active_cell(flow, false) and 1 or 0) "
	"  for bios = -1, 4 do "
	"    local session = diagen.session_start(bios, bios % 2 == 0, bios == 1) "
	"    out[#out + 1] = 'session:' .. bios .. '=' .. session.level .. '/' .. "
	"      (session.solid_query and 1 or 0) .. '/' .. "
	"      (session.escave_empty and 1 or 0) "
	"  end "
	"  diagen.finish_room(flow, 3, 3) "
	"  for i = 1, #flow do "
	"    out[#out + 1] = 's' .. i .. '=' .. flow[i].status "
	"  end "
	"  return table.concat(out, '|') "
	"end "
	"function diagen_snapshot_hash(text) "
	"  local hash = 2166136261 "
	"  for i = 1, #text do "
	"    hash = ((hash ~ string.byte(text, i)) * 16777619) & 0xffffffff "
	"  end "
	"  return hash, #text "
	"end "
	"diagen_snapshot = diagen_snapshot_run() "
	"diagen_snapshot_hash_value, diagen_snapshot_length_value = "
	"  diagen_snapshot_hash(diagen_snapshot)";

// FNV-1a over the fixed scenario above. Any change in answer/variant/phrase
// selection or cell activation order must update this value deliberately.
constexpr double kExpectedHash = 3024914874.0;
constexpr double kExpectedLength = 664.0;

} // namespace

int main() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("dialogs/diagen.lua", &error), "load diagen rules", error);
	Check(engine.LoadString(kScenario, "diagen snapshot", &error), "run snapshot", error);

	double hash = 0;
	double length = 0;
	if (!Eval(engine, "diagen_snapshot_hash_value", &hash, &error) ||
		!Eval(engine, "diagen_snapshot_length_value", &length, &error)) {
		engine.Shutdown();
		return 1;
	}

	if (hash != kExpectedHash || length != kExpectedLength) {
		std::cerr << "snapshot hash=" << static_cast<unsigned long long>(hash)
				  << " length=" << static_cast<unsigned long long>(length) << '\n';
		Check(false, "dialog snapshot");
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
