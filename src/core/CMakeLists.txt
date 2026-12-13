ADD_LIBRARY(vangers_core STATIC
	ai_destination.cpp
	ai_profile.cpp
	armor_rules.cpp
	bunch_rules.cpp
	bullet_rules.cpp
	clock_rules.cpp
	combat_rules.cpp
	device_rules.cpp
	dialog_rules.cpp
	diagen_rules.cpp
	gameplay_decisions.cpp
	inventory.cpp
	item_rules.cpp
	legacy_import.cpp
	mech_trade.cpp
	quest_rules.cpp
	rng.cpp
	reward_rules.cpp
	script_paths.cpp
	scripting_config.cpp
	sensor_rules.cpp
	session_rules.cpp
	shop.cpp
	shop_rules.cpp
	state_hash.cpp
	text_bridge.cpp
	theft_rules.cpp
	trade_rules.cpp
	universe.cpp
	vanger_rules.cpp
	world_generation.cpp
	world_item_rules.cpp
)

TARGET_INCLUDE_DIRECTORIES(vangers_core PUBLIC
	"${PROJECT_SOURCE_DIR}/src"
)
