#include "actint/action.h"

#include <iostream>
#include <set>
#include <string>

namespace {

bool check(bool condition, const std::string &message) {
	if (!condition)
		std::cerr << message << '\n';
	return condition;
}

} // namespace

int main() {
	bool ok = true;

	ok &= check(ACTINT_ACTION_COUNT == 66, "unexpected action count");

	std::set<int> values;
	std::set<std::string> names;
	for (int i = 0; i < ACTINT_ACTION_COUNT; i++) {
		const ActIntActionInfo &info = ACTINT_ACTIONS[i];
		ok &= check(info.name != nullptr, "action has no name");
		ok &= check(info.action != ActIntAction::none, "none is not a dispatchable action");
		ok &= check(
			values.insert(static_cast<int>(info.action)).second,
			std::string("duplicate action value: ") + info.name
		);
		ok &= check(
			names.insert(info.name).second, std::string("duplicate action name: ") + info.name
		);
		ok &= check(
			ActIntActionName(info.action) == info.name,
			std::string("name lookup failed: ") + info.name
		);

		ActIntAction parsed = ActIntAction::none;
		ok &= check(
			ActIntActionFromName(info.name, &parsed) && parsed == info.action,
			std::string("name parse failed: ") + info.name
		);
		ok &= check(
			ActIntActionFromEventCode(static_cast<int>(info.action)) == info.action,
			std::string("event code round-trip failed: ") + info.name
		);
	}

	ok &=
		check(ActIntActionName(ActIntAction::none) == nullptr, "none must not have a public name");
	ok &= check(
		ActIntActionFromEventCode(16) == ActIntAction::none, "ACI_MAX_EVENT must not be an action"
	);
	ok &= check(ActIntActionFromEventCode(0) == ActIntAction::none, "zero must not be an action");
	ok &= check(
		ActIntActionFromEventCode(ACTINT_ACTION_VALUE_MAX + 1) == ActIntAction::none,
		"out-of-range event code must be rejected"
	);

	ActIntAction parsed = ActIntAction::none;
	ok &= check(
		!ActIntActionFromName("not_an_action", &parsed), "unknown action name must be rejected"
	);
	ok &= check(!ActIntActionFromName("", &parsed), "empty action name must be rejected");

	ok &= check(
		ActIntActionFromUiCode(1) == ActIntAction::change_mode,
		"legacy UI code 1 must map to change_mode"
	);
	ok &= check(
		ActIntActionFromUiCode(51) == ActIntAction::init_avi_object,
		"legacy UI code 51 must map to init_avi_object"
	);
	ok &=
		check(ActIntActionFromUiCode(0) == ActIntAction::none, "legacy UI code 0 must be rejected");
	ok &= check(
		ActIntActionFromUiCode(ACTINT_UI_CODE_MAX + 1) == ActIntAction::none,
		"out-of-range legacy UI code must be rejected"
	);

	if (!ok) {
		std::cerr << "actint action registry test failed\n";
		return 1;
	}

	std::cout << "actint action registry test passed\n";
	return 0;
}
