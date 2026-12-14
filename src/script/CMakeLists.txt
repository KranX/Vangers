ADD_LIBRARY(vangers_script STATIC
	behavior_host.cpp
	object_handle.cpp
	game_data.cpp
	game_mode.cpp
	gameplay_hooks.cpp
	headless_save.cpp
	headless_world.cpp
	live_save.cpp
	live_session.cpp
	mod_manifest.cpp
	mod_behavior.cpp
	mod_diagnostics.cpp
	mod_hash.cpp
	mod_limits.cpp
	mod_schema.cpp
	mod_schema_compile.cpp
	mod_sandbox.cpp
	mod_schema_dump.cpp
	mod_schema_lua.cpp
	mod_tool.cpp
	script_engine.cpp
	script_host.cpp
	lua_object.cpp
	lua_runtime.cpp
	tabutask_host.cpp
	type_registry.cpp
	ui_model.cpp
	world_api.cpp
)

TARGET_INCLUDE_DIRECTORIES(vangers_script PUBLIC
	"${PROJECT_SOURCE_DIR}/src"
)

TARGET_LINK_LIBRARIES(vangers_script PUBLIC
	vangers_core
	vangers_lua
	toml11::toml11
)
