#include "core/bunch_rules.h"
#include "core/combat_rules.h"
#include "core/diagen_rules.h"
#include "core/gameplay_decisions.h"
#include "core/mech_trade.h"
#include "core/quest_rules.h"
#include "core/session_rules.h"
#include "core/text_bridge.h"
#include "core/vanger_rules.h"
#include "script/live_session.h"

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

bool Run(vangers::script::ScriptEngine &engine, const std::string &chunk, const std::string &name) {
	std::string error;
	const bool ok = engine.LoadString(chunk, name, &error);
	Check(ok, name, error);
	return ok;
}

class RecordingEffects: public vangers::script::LiveEffectSink {
  public:
	bool Apply(const vangers::script::EffectRequest &request, std::string *) override {
		requests.push_back(request);
		return true;
	}

	std::vector<vangers::script::EffectRequest> requests;
};

class RecordingAudio: public vangers::script::LiveAudioSink {
  public:
	bool Apply(const vangers::script::AudioRequest &request, std::string *) override {
		requests.push_back(request);
		return true;
	}

	std::vector<vangers::script::AudioRequest> requests;
};

} // namespace

int main() {
	using namespace vangers;
	using namespace vangers::core;
	using namespace vangers::script;

	LiveScriptSession session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	std::string error;
	Check(session.Initialize(&error), "initialize live decisions", error);
	if (!session.IsInitialized()) {
		return 1;
	}

	// The production plan loads the scalar bridge.
	bool found = false;
	for (const LiveModuleInfo &module : session.Modules()) {
		if (module.name == "live/decisions") {
			found = true;
			Check(module.status == LiveModuleStatus::Loaded, "decisions module loaded", module.detail);
		}
	}
	Check(found, "decisions module is in the live plan");

	// The in-game escave PARAMETERS overlay is layout-driven; the C++ InfoPanel
	// bridge calls this decision to get its five text rows.
	std::vector<DecisionValue> parameter_lines;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.parameters.decision",
			{DecisionValue::Number(42), DecisionValue::Number(7)},
			&parameter_lines,
			&error
		),
		"parameters panel decision",
		error
	);
	Check(
		parameter_lines.size() == 10,
		"parameters panel rows",
		std::to_string(parameter_lines.size())
	);
	if (parameter_lines.size() == 10) {
		Check(parameter_lines[0].text == "LUCK", "parameters luck label", parameter_lines[0].text);
		Check(
			parameter_lines[2].kind == DecisionValueKind::Number &&
				parameter_lines[2].number == 42,
			"parameters luck value",
			std::to_string(parameter_lines[2].number)
		);
		Check(!parameter_lines[1].boolean, "parameters luck not highlighted");
		Check(parameter_lines[6].text == "DOMINANCE", "parameters dominance label");
		Check(
			parameter_lines[8].kind == DecisionValueKind::Number &&
				parameter_lines[8].number == 7,
			"parameters dominance value",
			std::to_string(parameter_lines[8].number)
		);
	}

	// The shop PricePanel keeps ActInt's InfoPanel but takes labels, row order
	// and stat selection from ui/panels/shop_price.
	std::vector<DecisionValue> price_lines;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.shop_price.decision",
			{
				DecisionValue::String("item"),
				DecisionValue::String("weapon"),
				DecisionValue::Boolean(true),
				DecisionValue::Boolean(true),
				DecisionValue::Boolean(false),
				DecisionValue::Boolean(false),
				DecisionValue::Boolean(false),
				DecisionValue::String("Gun"),
				DecisionValue::Number(10),
				DecisionValue::Number(5),
				DecisionValue::String("1"),
				DecisionValue::String("2"),
				DecisionValue::String("3"),
				DecisionValue::String("4"),
				DecisionValue::String(""),
				DecisionValue::String(""),
				DecisionValue::String(""),
				DecisionValue::String(""),
				DecisionValue::String(""),
				DecisionValue::String(""),
				DecisionValue::String(""),
				DecisionValue::String(""),
			},
			&price_lines,
			&error
		),
		"shop price panel decision",
		error
	);
	Check(
		price_lines.size() == 12,
		"shop price panel rows",
		std::to_string(price_lines.size())
	);
	if (price_lines.size() == 12) {
		Check(price_lines[0].text == "Gun", "shop price name", price_lines[0].text);
		Check(price_lines[2].text == "Cost: 10 $", "shop price cost", price_lines[2].text);
		Check(price_lines[4].text == "Damage: 1", "shop price damage", price_lines[4].text);
		Check(price_lines[10].text == "Burst: 4", "shop price burst", price_lines[10].text);
	}

	std::vector<DecisionValue> info_lines;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.shop_info.decision",
			{
				DecisionValue::String("Mech"),
				DecisionValue::Boolean(true),
				DecisionValue::Number(42),
				DecisionValue::Boolean(true),
				DecisionValue::Boolean(false),
			},
			&info_lines,
			&error
		),
		"shop info panel decision",
		error
	);
	Check(
		info_lines.size() == 4,
		"shop info panel rows",
		std::to_string(info_lines.size())
	);
	if (info_lines.size() == 4) {
		Check(info_lines[0].text == "Mech", "shop info name", info_lines[0].text);
		Check(info_lines[2].text == "Cost: 42 $", "shop info cost", info_lines[2].text);
	}

	// The shop list menu content is filtered by ui/panels/shop_list while
	// ActInt keeps building and drawing the legacy fncMenu.
	std::vector<DecisionValue> list_rows;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.shop_list.decision",
			{
				DecisionValue::String("item"),
				DecisionValue::Number(3),
				DecisionValue::Boolean(true),
				DecisionValue::Boolean(true),
				DecisionValue::Number(0),
				DecisionValue::String("Item A"),
				DecisionValue::Number(10),
				DecisionValue::Boolean(true),
				DecisionValue::Boolean(true),
				DecisionValue::Number(1),
				DecisionValue::String("Weapon"),
				DecisionValue::Number(11),
				DecisionValue::Boolean(false),
				DecisionValue::Boolean(true),
				DecisionValue::Number(0),
				DecisionValue::String("Hidden"),
				DecisionValue::Number(12),
			},
			&list_rows,
			&error
		),
		"shop list menu decision",
		error
	);
	Check(
		list_rows.size() == 2,
		"shop list menu rows",
		std::to_string(list_rows.size())
	);
	if (list_rows.size() == 2) {
		Check(list_rows[0].text == "Item A", "shop list item name", list_rows[0].text);
		Check(
			list_rows[1].kind == DecisionValueKind::Number && list_rows[1].AsInt() == 10,
			"shop list item code",
			std::to_string(list_rows[1].AsInt())
		);
	}

	// The inventory InfoPanel keeps ActInt's pixels but takes its rows from
	// ui/panels/inventory_info.
	std::vector<DecisionValue> inventory_lines;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.inventory_info.decision",
			{
				DecisionValue::String("RUBBOX"),
				DecisionValue::Number(2),
				DecisionValue::Boolean(true),
				DecisionValue::String("Load: 3"),
				DecisionValue::Boolean(true),
				DecisionValue::Boolean(true),
				DecisionValue::Number(42),
				DecisionValue::String("A box."),
				DecisionValue::String("Handle with care."),
			},
			&inventory_lines,
			&error
		),
		"inventory info panel decision",
		error
	);
	Check(
		inventory_lines.size() == 10,
		"inventory info panel rows",
		std::to_string(inventory_lines.size())
	);
	if (inventory_lines.size() == 10) {
		Check(inventory_lines[0].text == "RUBBOX", "inventory info name", inventory_lines[0].text);
		Check(inventory_lines[6].text == "Load: 3", "inventory info load", inventory_lines[6].text);
		Check(
			inventory_lines[8].text == "Cost: 42 $",
			"inventory info price",
			inventory_lines[8].text
		);
	}

	// The dialog answer menu keeps the legacy fncMenuSet; its three groups and
	// zero-based answer codes come from ui/panels/dialog_answers.
	std::vector<DecisionValue> dialog_rows;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.dialog_answers.decision",
			{
				DecisionValue::Boolean(true),
				DecisionValue::String("Choose:"),
				DecisionValue::Number(2),
				DecisionValue::Boolean(true),
				DecisionValue::String("Thank you."),
				DecisionValue::String("Yes"),
				DecisionValue::String("No"),
			},
			&dialog_rows,
			&error
		),
		"dialog answer menu decision",
		error
	);
	Check(
		dialog_rows.size() == 12,
		"dialog answer menu rows",
		std::to_string(dialog_rows.size())
	);
	if (dialog_rows.size() == 12) {
		Check(dialog_rows[0].AsInt() == 0, "dialog prefix kind");
		Check(dialog_rows[1].text == "Choose:", "dialog prefix text", dialog_rows[1].text);
		Check(dialog_rows[3].AsInt() == 1, "dialog answer kind");
		Check(dialog_rows[4].text == "Yes", "dialog answer text", dialog_rows[4].text);
		Check(dialog_rows[8].AsInt() == 1, "dialog second answer code");
		Check(dialog_rows[9].AsInt() == 2, "dialog postfix kind");
		Check(dialog_rows[10].text == "Thank you.", "dialog postfix text", dialog_rows[10].text);
	}

	std::vector<DecisionValue> pickup_state;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.inventory_pickup.decision",
			{DecisionValue::String("items"), DecisionValue::Boolean(false)},
			&pickup_state,
			&error
		),
		"inventory pickup decision",
		error
	);
	Check(
		pickup_state.size() == 1 && pickup_state[0].kind == DecisionValueKind::Boolean &&
			pickup_state[0].boolean,
		"inventory pickup toggled on"
	);

	std::vector<DecisionValue> time_rows;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.time_info.decision",
			{
				DecisionValue::Number(5),
				DecisionValue::Number(3),
				DecisionValue::Number(4),
				DecisionValue::Number(9),
			},
			&time_rows,
			&error
		),
		"time panel decision",
		error
	);
	Check(
		time_rows.size() == 2,
		"time panel rows",
		std::to_string(time_rows.size())
	);
	if (time_rows.size() == 2) {
		Check(time_rows[0].text == "Day", "time panel label", time_rows[0].text);
		Check(time_rows[1].text == "  5 03:04:09", "time panel time", time_rows[1].text);
	}

	std::vector<DecisionValue> world_message_count;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.world_messages.count",
			{},
			&world_message_count,
			&error
		),
		"world message count decision",
		error
	);
	Check(
		world_message_count.size() == 1 && world_message_count[0].AsInt() == 52,
		"world message count",
		world_message_count.empty() ? std::string("empty")
									: std::to_string(world_message_count[0].AsInt())
	);

	std::vector<DecisionValue> world_message;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.world_messages.decision",
			{DecisionValue::Number(1), DecisionValue::String("en")},
			&world_message,
			&error
		),
		"world message decision",
		error
	);
	Check(
		world_message.size() == 11,
		"world message fields",
		std::to_string(world_message.size())
	);
	if (world_message.size() == 11) {
		Check(world_message[0].AsInt() == 0, "world message type");
		Check(world_message[1].AsInt() == 3, "world message line count");
		Check(world_message[2].AsInt() == 90, "world message time");
		Check(world_message[3].AsInt() == 175, "world message color");
		Check(
			world_message[4].text == "Passage to Fostral in sight...",
			"world message text",
			world_message[4].text
		);
	}

	std::vector<DecisionValue> world_message_ru;
	Check(
		session.Engine().CallDecision(
			"vangers.ui.world_messages.decision",
			{DecisionValue::Number(1), DecisionValue::String("ru")},
			&world_message_ru,
			&error
		),
		"world message ru decision",
		error
	);
	if (world_message_ru.size() == 11) {
		Check(
			world_message_ru[4].text == "Виден Коридор на Фострал...",
			"world message ru text",
			world_message_ru[4].text
		);
	}

	// The default hook mirrors the C++ rule for a few representative events.
	const VangerEventDecision thief = DecideVangerEvent(VangerEvent::Thief, true);
	Check(thief.action == VangerEventAction::ThiefEscave, "Lua thief action");
	const VangerEventDecision passage = DecideVangerEvent(VangerEvent::PassageArrival, false);
	Check(passage.status == VangerEventStatus::PassageGap, "Lua passage status");
	Check(passage.timer == VangerEventTimer::PassageGap, "Lua passage timer");
	Check(passage.shift_orders, "Lua passage shift");

	// Overriding the Lua function proves the core call site goes through Lua,
	// not just through the matching C++ fallback.
	Check(
		Run(
			session.Engine(),
			"vangers.live.decisions.vanger_event = function() "
			"return 'destroy', 'unchanged', 'unchanged', true end",
			"override vanger decision"
		),
		"override vanger decision"
	);
	const VangerEventDecision overridden = DecideVangerEvent(VangerEvent::Thief, true);
	Check(overridden.action == VangerEventAction::Destroy, "Lua override action");
	Check(overridden.shift_orders, "Lua override shift");

	// Other domains route as well.
	const DamageResult damage = ApplyBulletDamage(100, 50, 20, 10, 10, true);
	Check(damage.armor == 100 && damage.energy == 30, "Lua bullet damage");
	Check(ApplyCollisionDamage(10, 4) == 6, "Lua collision damage");

	const MechTradePrice price = AdjustMechTradePrice(100, 50, 2, 4, 0, true, false);
	Check(price.buy == 125 && price.sell == 37, "Lua mech trade price");
	const MechTradePrice clamped = ClampMechTradePrice(100, 120, false);
	Check(clamped.buy == 100 && clamped.sell == 100, "Lua mech clamp");

	const BunchCycleTransition transition = TickBunchCycle(false, 3, 1, 4, false, true, false);
	Check(transition.resource == 2 && !transition.cycle_complete, "Lua bunch tick");
	Check(CanReceiveCultGoods(true, false), "Lua cult goods");
	bool completed = false;
	Check(AdvanceTabuTask(2, 5, 3, &completed) == 0 && completed, "Lua tabu task");

	DialogSpecialView view;
	view.has_room = true;
	Check(
		SelectDialogSpecialPhrase(DialogSpecialRequest::Prefix, view) ==
			DialogSpecialPhrase::Prefix,
		"Lua dialog phrase"
	);
	Check(PlanEmuQuant(true, true, false, false) == EmuQuantAction::Step, "Lua emu quant");
	Check(
		PlanEscaveExit(true, true, false) == ExitDestination::Spot,
		"Lua escave exit"
	);
	Check(
		PlanSpotExit(false, false, false) == ExitDestination::Escave,
		"Lua spot exit"
	);
	Check(!CanShiftVangerOrders(true, false), "Lua shift orders");

	Check(PlanMainMenuExit(true) == MainMenuAction::Quit, "Lua main menu quit");
	Check(PlanMainMenuExit(false) == MainMenuAction::NewGame, "Lua main menu new game");
	Check(
		Run(
			session.Engine(),
			"vangers.live.decisions.main_menu = function(quit) "
			"return quit and 'new_game' or 'quit' end",
			"override main menu decision"
		),
		"override main menu decision"
	);
	Check(PlanMainMenuExit(true) == MainMenuAction::NewGame, "Lua main menu override");

	// A throwing Lua rule must fall back to C++ and be reported.
	Check(
		Run(
			session.Engine(),
			"vangers.live.decisions.bullet_damage = function() error('decision boom') end",
			"break bullet decision"
		),
		"break bullet decision"
	);
	const DamageResult fallback = ApplyBulletDamage(100, 50, 20, 10, 10, true);
	Check(fallback.armor == 100 && fallback.energy == 30, "Lua error falls back to C++");
	Check(session.DecisionFailures() > 0, "decision failure count");
	Check(
		session.LastDecisionError().find("decision boom") != std::string::npos,
		"decision failure message",
		session.LastDecisionError()
	);

	// Transient FX/audio requests are drained once per tick into host sinks.
	RecordingEffects effects;
	RecordingAudio audio;
	session.SetEffectSink(&effects);
	session.SetAudioSink(&audio);
	Check(
		Run(
			session.Engine(),
			"vangers.fx.request('deform', 'destroy_deform', { x = 1, y = 2 }) "
			"vangers.fx.request('effect', 'explosion') "
			"vangers.fx.request('crater', 'water_particles') "
			"vangers.audio.request('explosion_cruster', 128) "
			"vangers.audio.request('collision') "
			"vangers.audio.play_music('ST_INTRO')",
			"queue intents"
		),
		"queue intents"
	);
	Check(session.Engine().EffectRequests().size() == 3, "effect queue before tick");
	Check(session.Engine().AudioRequests().size() == 3, "audio queue before tick");
	Check(session.Tick(1, &error), "tick intents", error);
	Check(effects.requests.size() == 3, "effect sink count");
	Check(audio.requests.size() == 3, "audio sink count");
	Check(
		audio.requests.size() == 3 &&
			audio.requests[2].kind == AudioRequestKind::Music &&
			audio.requests[2].name == "ST_INTRO",
		"music intent sink"
	);
	Check(session.EffectRequestsApplied() == 3, "effect applied count");
	Check(session.AudioRequestsApplied() == 3, "audio applied count");
	Check(session.Engine().EffectRequests().empty(), "effect queue drained");
	Check(session.Engine().AudioRequests().empty(), "audio queue drained");
	Check(session.Tick(2, &error), "tick without new intents", error);
	Check(effects.requests.size() == 3 && audio.requests.size() == 3, "intents are not replayed");

	// Per-tick rate limit keeps the host queue bounded.
	Check(
		Run(
			session.Engine(),
			"for i = 1, 20 do "
			"  assert(vangers.fx.request('effect', 'explosion', { power = i })) "
			"end",
			"queue many effects"
		),
		"queue many effects"
	);
	const std::uint64_t dropped_before = session.IntentRequestsDropped();
	Check(session.Tick(3, &error), "tick rate limited intents", error);
	Check(effects.requests.size() == 19, "effect rate limit");
	Check(session.IntentRequestsDropped() == dropped_before + 4, "effect drop count");

	// The save contract is the vangers.save registry: module state stored there
	// survives SaveScriptState/LoadScriptState, including values written by a
	// reloaded module.
	Check(
		Run(
			session.Engine(),
			"vangers.save.set('decision_module_state', 42) "
			"vangers.timer.after(5, function() end, 'decision_module_timer')",
			"write module state"
		),
		"write module state"
	);
	std::string script_state;
	Check(session.SaveScriptState(&script_state, &error), "save module state", error);
	Check(
		Run(
			session.Engine(),
			"vangers.save.set('decision_module_state', 99)",
			"mutate module state"
		),
		"mutate module state"
	);
	Check(session.LoadScriptState(script_state, &error), "load module state", error);
	Check(
		Run(
			session.Engine(),
			"assert(vangers.save.get('decision_module_state') == 42, 'module state restored')",
			"verify module state"
		),
		"verify module state"
	);

	// Live text catalogs feed the same provider used by the legacy .text loader.
	Check(
		Run(
			session.Engine(),
			"vangers.live.text.add(vangers.text.new('en', "
			"{ ['data/test.text'] = 'hello\\0world' }))",
			"register text catalog"
		),
		"register text catalog"
	);
	const TextBridge *text_bridge = CurrentTextBridge();
	Check(text_bridge != nullptr && text_bridge->load != nullptr, "text bridge installed");
	if (text_bridge != nullptr && text_bridge->load != nullptr) {
		const auto text = text_bridge->load("data/test.text");
		Check(text.has_value(), "text bridge hit");
		if (text) {
			Check(text->size() == 11 && (*text)[5] == '\0', "text bridge preserves bytes");
		}
		Check(!text_bridge->load("data/missing.text").has_value(), "text bridge miss");
	}

	session.Shutdown();

	// Hooks must be removed with the session so the legacy game keeps working.
	const VangerEventDecision after = DecideVangerEvent(VangerEvent::Thief, true);
	Check(after.action == VangerEventAction::ThiefEscave, "hooks cleared on shutdown");
	Check(CurrentTextBridge() == nullptr, "text bridge cleared on shutdown");

	return failures == 0 ? 0 : 1;
}
