#ifndef VANGERS_SCRIPT_UI_MODEL_H
#define VANGERS_SCRIPT_UI_MODEL_H

#include "script_engine.h"

#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

// One per-location override for a widget whose source geometry/art depends on
// the active escave. The live escave screen keeps its native iScreen objects,
// so the C++ renderer uses the variant only for drawing and hit boxes; the
// native object still runs the button events.
struct UiWidgetVariant {
	int location = 0;
	int x = 0;
	int y = 0;
	int w = 0;
	int h = 0;
	int level = -1;
	int bmp_level = -1;
	std::string file;
};

// One source row of a native ActInt fncMenu. `label` is the resolved catalog
// text; the C++ renderer converts it to CP866 before comparing it with the
// live menu item name.
struct UiWidgetMenuRow {
	std::string text;
	std::string label;
	int function_code = -1;
	int submenu = 0;
	int bitmap_submenu = 0;
};

struct UiWidgetModel {
	std::string id;
	std::string kind;
	std::string text;
	std::string label;
	std::string alt_label;
	std::string action;
	int x = 0;
	int y = 0;
	int w = 0;
	int h = 0;
	// Optional native-object position for image widgets whose hit box differs
	// from the source object position (the main-menu bugs auto-size to the left
	// by their shadow, while the hit box keeps the full visual span).
	int obj_x = -1;
	int obj_y = -1;
	// Native bitmap objects keep a shadow margin that expands the auto-sized
	// hit box to the left; the menu Bug* objects use 15 instead of the iscreen
	// default 20.
	int shadow_size = -1;
	int font = -1;
	int terrain = -1;
	int level = -1;
	int scale = 0;
	int max_value = 0;
	// Key-binding widgets name one legacy iControlID slot; the C++ renderer
	// resolves the label from the live controls table and captures a scancode
	// when the widget is clicked.
	int control = 0;
	int control_slot = 0;
	int space = -1;
	// Text blocks and terrain bitmaps keep the legacy iscreen art. `file` is a
	// localized text file or a raw indexed BMP path; `bmp_level` is the bitmap
	// null level added to every non-zero pixel.
	std::string file;
	// Per-location overrides for native screens whose geometry/art changes
	// with the location (for example the l0..l6 escave chrome). A widget with
	// variants but no match for the active location is hidden.
	std::vector<UiWidgetVariant> variants;
	// In-game screens keep their original iscreen object while the chrome is
	// being migrated: the layout names the object, C++ copies its dynamic
	// geometry/bitmap so the live ESCAVE entry uses the location-specific art.
	std::string legacy_object;
	// Native-page rows whose events still live in the iScreen graph. The layout
	// owns the text and geometry; the renderer reads the live object's height
	// scale and smooth level so selection and press animation stay identical.
	// The binding disappears once the page events move to named actions.
	std::string native_object;
	// Read the displayed string from the bound native object instead of the
	// layout label. Used for text inputs and trigger states whose content is
	// owned by the native screen while the layout owns the position/style.
	bool native_text = false;
	// Shared layouts can describe the union of several native pages. When the
	// bound object is absent from the current page, the widget is not drawn and
	// does not take clicks; the native page keeps deciding which rows exist.
	bool native_visible = false;
	// Place the live text at the bound native element's x instead of the layout
	// box. Trigger states are centered inside the widest state by the native
	// object; using its live element x reproduces that offset exactly.
	bool native_center = false;
	// Source-first ACS content. The layout also carries the object ID and the
	// native drawing parameters so C++ can build the original ACS object from
	// TOML instead of reading a compiled .uib screen.
	int acs_id = 0;
	int acs_font = 0;
	bool acs_iscreen_font = true;
	int acs_string_len = 0;
	int acs_space = 1;
	std::string acs_align = "center";
	int acs_colors[3] = {-1, -1, -1};
	std::string acs_resource;
	std::string acs_secondary_resource;
	int acs_active_w = 0;
	int acs_active_h = 0;
	bool acs_background = false;
	// Save screens number their input fields by the original slot index. The
	// renderer uses it for slot-name/input helpers; other ACS screens leave it
	// at -1.
	int acs_slot = -1;
	// Optional frame sequence for base objects. Start/end -1 resolve to the
	// resource's last frame in the native object model.
	int acs_sequence = 0;
	int acs_frame_start = 0;
	int acs_frame_end = -1;
	int acs_frame_delta = 1;
	// Live ActInt overlay widgets bind by native object identity: aButton IDs,
	// invMatrix type, CounterPanel ID, the active InfoPanel or an IBS
	// background. The layout owns order/actions; ActInt keeps drawing.
	int legacy_actint_button = 0;
	int legacy_actint_matrix = 0;
	int legacy_actint_counter = 0;
	int legacy_actint_info_panel = 0;
	int legacy_actint_ibs = 0;
	// Shop page overlay: fncMenu type, InfoPanel type and the native Avi00
	// iscreen object.
	int legacy_actint_menu = 0;
	int legacy_actint_panel_type = 0;
	int legacy_actint_avi = 0;
	// Dialog/world-message overlay: the native answer fncMenuSet (qMenu), the
	// phrase InfoPanel (by type) and the AI/world prompt text block. The
	// layout owns their structure while ActInt keeps drawing and timing them.
	int legacy_actint_quest_menu = 0;
	int legacy_actint_prompt = 0;
	// Surface HUD indicators use their native aIndData ID (0 is a valid ID).
	int legacy_actint_indicator = -1;
	// Source model of a native ActInt fncMenu. The layout names the menu type,
	// visible row count, chrome bitmap assets and source rows; C++ validates the
	// live native menu against them while ActInt keeps drawing and running it.
	int menu_type = 0;
	int menu_visible_items = 0;
	bool menu_range_font = false;
	std::string menu_bitmap;
	std::string menu_ibs;
	std::vector<UiWidgetMenuRow> rows;
	std::string align_y = "top";
	int bmp_level = -1;
	// The intro reader loops over one or more text files, `page_lines` lines
	// per page, and updates the label named by `title_id` on text changes.
	std::vector<std::string> files;
	std::vector<std::string> titles;
	std::string title_id;
	int page_lines = 0;
	// Logo/button press target; 0 keeps the credits default (-200).
	int press_scale = 0;
	std::string align = "left";
	int align_offs = 0;
	int align_offs_y = 0;
	int row_height = 0;
	bool focusable = true;
	bool visible = true;
};

struct UiScreenModel {
	std::string name;
	int width = 0;
	int height = 0;
	// Source-first ACS screen content: the original background asset and
	// screen id. ACS widgets carry the rest of the object graph.
	int acs_screen_id = 0;
	int acs_background_id = 0;
	std::string acs_background;
	std::vector<UiWidgetModel> widgets;

	const UiWidgetModel *Find(std::string_view id) const;
};

// Optional action payload fields. Only the fields with a `has_*` flag are
// published to Lua, so the screen validators keep their normal defaults.
struct UiActionPayload {
	bool has_index = false;
	int index = 0;
	bool has_slot = false;
	int slot = 0;
	bool has_delta = false;
	int delta = 0;
	bool has_name = false;
	std::string name;
	bool has_has_save = false;
	bool has_save = false;
	bool has_channel = false;
	std::string channel;
	bool has_value = false;
	int value = 0;
	bool has_enabled = false;
	bool enabled = false;
};

struct UiActionResult {
	bool ok = false;
	std::string action;
	std::string screen;
	std::string command;
};

// Calls `vangers.ui.renderer.start(name)` and reads the returned model. The
// renderer must be loaded through `vangers.require("ui/renderer")` first.
bool StartUiScreen(
	ScriptEngine &engine,
	std::string_view name,
	UiScreenModel *screen,
	std::string *error = nullptr
);

// Calls `vangers.ui.renderer.model(name)` without changing the screen stack.
bool LoadUiScreen(
	ScriptEngine &engine,
	std::string_view name,
	UiScreenModel *screen,
	std::string *error = nullptr
);

// Applies the per-location variants of an already loaded screen. Widgets that
// carry variants but no entry for `location` become hidden, so location-only
// buttons (for example the shop's mechos sign) disappear exactly like the
// original screen.
void ApplyUiWidgetVariants(UiScreenModel *screen, int location);

// Calls `vangers.ui.renderer.set_language(code)` and invalidates the resolved
// screen models so the next screen load picks up the new catalog.
bool SelectUiLanguage(
	ScriptEngine &engine,
	std::string_view language,
	std::string *error = nullptr
);

// Calls `vangers.ui.renderer.text(key)` for labels generated in C++ (for
// example save-slot placeholders). The returned string stays UTF-8.
bool LookupUiText(
	ScriptEngine &engine,
	std::string_view key,
	std::string *value,
	std::string *error = nullptr
);

// Calls `vangers.ui.renderer.activate(screen, action, payload)`. A rejected
// action returns false and fills `error`; Lua still owns validation.
bool ActivateUiAction(
	ScriptEngine &engine,
	std::string_view screen,
	std::string_view action,
	const UiActionPayload &payload,
	UiActionResult *result,
	std::string *error = nullptr
);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_UI_MODEL_H
