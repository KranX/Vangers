#ifndef VANGERS_UVS_LIVE_BRIDGE_H
#define VANGERS_UVS_LIVE_BRIDGE_H

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct uvsVanger;
struct XStream;

namespace vangers::script {
class LiveScriptSession;
}

// Unit state copied from the live ActionDispatcher once per live tick. The
// values are raw legacy integers; armor and energy use the fixed-point scale of
// VangerUnit. Actors without an active unit have has_unit == false and zero
// state.
struct uvsLiveUnitState {
	bool has_unit = false;
	int armor = 0;
	int max_armor = 0;
	int energy = 0;
	int max_energy = 0;
	int oxygen = 0;
	int max_oxygen = 0;
	int volume = 0;
	int max_volume = 0;
	int angle = 0;
};

// Optional scripting bridge for the live game. It is enabled with
// --scripting=on or the legacy VANGERS_LIVE_SCRIPTING environment switch,
// mirrors the real uvsVanger list into scripts and applies validated commands.
// Start initializes modules/hooks early (main menu); Tick publishes actors and
// runs one script frame.
bool uvsLiveScriptingStart();
// Appends data-only mod item definitions to the live uvsItemTable after the
// legacy item.prm load. Base indices stay unchanged; invalid definitions are
// skipped. No-op without a live session or mod items.
bool uvsLiveApplyItemDefinitions();
// Rebuilds scripted device prototypes from the live type catalog. Called after
// ItemsDispatcher::Init so the appended item table and base device templates
// are ready. No-op without a live session.
bool uvsLiveRegisterScriptedDeviceTypes();
// Inserts data-only mod mechs into the live uvsMechosTable before the shop
// distribution pass. No-op without a live session or mod mechs.
bool uvsLiveApplyMechDefinitions();
// Applies data-only world replacements to existing uvs world slots after the
// legacy worlds.prm load. New slots are appended by
// uvsLiveApplyWorldAdditions(). No-op without a live session or mod worlds.
bool uvsLiveApplyWorldDefinitions();
bool uvsLiveApplyWorldAdditions();
// Repositions existing escaves/spots after the stationary arrays are linked.
// No town is added or re-linked. No-op without a live session or mod towns.
bool uvsLiveApplyTownDefinitions();
// Adds pack towns by cloning a template before the stationary arrays are
// linked. No-op without a live session or mod town additions.
bool uvsLiveApplyTownAdditions();
// Clones template bunches for pack towns after bunches.prm has loaded. New
// towns added before bunches load have no Pbunch yet; this pass gives them an
// independent cycle table. Existing saved bunches are left untouched.
bool uvsLiveApplyTownBunches();
// Adds pack passages between existing worlds before the per-world passage
// arrays are linked. No-op without a live session or mod passages.
bool uvsLiveApplyPassageDefinitions();
// Appends pack tabutask offers to the last tabutask.prm town group before the
// TabuTable is built. Base task ids never move. No-op without a live session
// or mod offers.
bool uvsLiveApplyTabutaskDefinitions();
// Rejects a type-aware save before the legacy world/vanger tables are mutated.
// Saves without the footer (legacy or ext-off) are accepted here; their live
// state is still checked by uvsLiveScriptingLoad. No-op without a live session.
bool uvsLivePreflightSave(XStream &stream, std::string *error = nullptr);
// Queues one legacy tabutask lifecycle notification for the next live script
// tick. kind is one of the UVS_LIVE_TABUTASK_* values; resolution is 1 good,
// -1 bad and 0 none. No-op without a live session.
enum uvsLiveTabutaskEventKind {
	UVS_LIVE_TABUTASK_ACTIVATE = 1,
	UVS_LIVE_TABUTASK_RESOLVE = 2,
	UVS_LIVE_TABUTASK_ERASE = 3,
	UVS_LIVE_TABUTASK_CYCLE = 4,
};
void uvsLiveNotifyTabutaskEvent(int kind, int index, int resolution);
// Refreshes the Lua mode context and runs its start/tick hooks before a world
// or escave entry creates the local vanger. This makes set_spawn() available
// to NetworkGameModeSpawnPoint() before the first in-world script tick.
void uvsLivePrepareGameModeWorldEntry();
void uvsLiveScriptingTick(std::uint64_t tick);
// Updates rendered scripted objects before the legacy object sort. No-op
// without a live session. The legacy world owns model/terrain state.
void uvsLiveScriptedWorldQuant();
// Drops rendered scripted objects when the legacy world is reopened or a save
// is loaded. Headless scripted state is kept.
void uvsLiveScriptedWorldReset();

// Null before Start or when live scripting is disabled. The layout renderer
// uses it for Lua-backed UI models/actions; gameplay code keeps using the
// higher-level hooks above.
vangers::script::LiveScriptSession *uvsLiveScriptingSession();

// Name of the world the local player is in, or an empty string when the world
// table is not ready. The live mode context uses it so Lua can compare actor
// world names with replicated entity world indices.
const char *uvsLiveCurrentWorldName();

// Shows a transient legacy world message. Scripted modes use it for compact
// HUD status lines such as hold timers; the text is not replicated.
void uvsLiveShowWorldMessage(const char *text);

// True when the live session is running, scripting is in On mode and the
// layout UI renderer is enabled. The menu falls back to legacy otherwise.
bool uvsLiveUiRendererEnabled();

// Appends/reads the optional live script registry blob at the end of a save
// stream. Old saves without the blob load normally; a load defers the state
// until the next script session is created.
void uvsLiveScriptingSave(XStream &stream);
void uvsLiveScriptingLoad(XStream &stream);

// Scans ActD once and fills the state for every live VangerUnit, keyed by its
// uvsVanger. The map is cleared first.
void uvsLiveCollectUnitStates(std::unordered_map<const uvsVanger *, uvsLiveUnitState> *states);

// One centered line of a legacy actint InfoPanel. Text is UTF-8 from the UI
// catalog; callers convert it to CP866 before passing it to InfoPanel.
struct uvsLiveUiLine {
	std::string text;
	bool highlight = false;
};

// Expands the layout-driven escave PARAMETERS overlay for the live values.
// Returns false when live scripting is off, the module is missing or the Lua
// call fails; the caller then keeps the original C++ lines.
bool uvsLiveParameterLines(int luck, int dominance, std::vector<uvsLiveUiLine> *lines);

// Raw selected shop entry for the PricePanel formatter. `mode` is "mech" or
// "item"; `kind` is "weapon", "device", "ammo" or "other". The stat strings
// are the fixed-width pData fields copied by the caller.
struct uvsLiveShopPriceData {
	std::string mode;
	std::string kind;
	bool has_data = false;
	bool has_params = false;
	bool sell = false;
	bool world_unable = false;
	bool broken = false;
	std::string name;
	int price = 0;
	int sell_price = 0;
	std::string damage;
	std::string load;
	std::string shots;
	std::string burst;
	std::string energy_shield;
	std::string restoring_speed;
	std::string mechanic_armor;
	std::string velocity;
	std::string spiral_capacity;
	std::string air_reserve;
	std::string working_time;
	std::string in_pack;
};

// Expands the shop PricePanel rows from ui/panels/shop_price.lua.
bool uvsLiveShopPriceLines(const uvsLiveShopPriceData &data, std::vector<uvsLiveUiLine> *lines);

// Expands the right shop InfoPanel (owned mech name + sell price) from
// ui/panels/shop_info.lua.
bool uvsLiveShopInfoLines(
	const std::string &name,
	bool has_data,
	int sell_price,
	bool has_shop,
	bool world_unable,
	std::vector<uvsLiveUiLine> *lines
);

// One candidate row of the shop list menu. The original menu lists mechs,
// items and weapons with live data and a name; `class_id` splits the two item
// classes. Names are UTF-8 for Lua and are converted back by the caller.
struct uvsLiveShopListEntry {
	bool has_data = false;
	bool has_name = false;
	int class_id = 0;
	std::string name;
	int code = 0;
};

struct uvsLiveShopListRow {
	std::string name;
	int code = 0;
};

// Filters the shop list candidates through ui/panels/shop_list.lua while
// keeping the original row order. `mode` is "mech", "item" or "weapon".
bool uvsLiveShopListRows(
	const std::string &mode,
	const std::vector<uvsLiveShopListEntry> &entries,
	std::vector<uvsLiveShopListRow> *rows
);

// Raw inventory item info for ui/panels/inventory_info.lua: the item name,
// description lines, optional load row and optional sell price. Strings are
// UTF-8; callers convert the returned rows back to CP866.
struct uvsLiveInventoryInfoData {
	std::string name;
	std::vector<std::string> comments;
	bool has_load = false;
	std::string load;
	bool has_price = false;
	bool price_defined = false;
	int price = 0;
};

bool uvsLiveInventoryInfoLines(
	const uvsLiveInventoryInfoData &data,
	std::vector<uvsLiveUiLine> *lines
);

// One row of the legacy dialog answer menu set. `kind` is 0 for the optional
// prefix menu, 1 for the answer menu and 2 for the optional postfix menu; the
// answer codes are the original zero-based indices. Text is UTF-8.
struct uvsLiveDialogMenuRow {
	int kind = 0;
	std::string text;
	int code = 0;
};

bool uvsLiveDialogMenuRows(
	bool has_prefix,
	const std::string &prefix,
	const std::vector<std::string> &answers,
	bool has_postfix,
	const std::string &postfix,
	std::vector<uvsLiveDialogMenuRow> *rows
);

// Returns the new state of the inventory pickup toggle. `kind` is "items" or
// "weapons".
bool uvsLiveInventoryPickup(const std::string &kind, bool current, bool *enabled);

// Returns the localized tutorial/prompt text for a native ActInt button or
// indicator ID. The result is UTF-8; the native prompt path converts it to
// CP866. Returns false when scripting is off or the ID has no catalog entry.
bool uvsLiveActIntPrompt(int id, std::string *text);

// Returns the two rows of the game time InfoPanel. Text is UTF-8; the caller
// keeps the legacy special color for the time row.
bool uvsLiveTimePanelLines(
	int day,
	int hour,
	int minute,
	int second,
	std::string *label,
	std::string *time_text
);

// One line of an AI/world message. The text is UTF-8; time/color are the
// legacy prompt timings/colors.
struct uvsLiveWorldMessageLine {
	int time = 0;
	int color = 0;
	std::string text;
};

struct uvsLiveWorldMessage {
	int type = 0;
	std::vector<uvsLiveWorldMessageLine> lines;
};

// Loads the full world message catalog for `language` ("en" or "ru") from
// ui/panels/world_messages.lua.
bool uvsLiveWorldMessages(const std::string &language, std::vector<uvsLiveWorldMessage> *messages);

#endif // VANGERS_UVS_LIVE_BRIDGE_H
