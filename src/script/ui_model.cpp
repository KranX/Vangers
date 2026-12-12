#include "ui_model.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

#include <algorithm>
#include <cstring>
#include <utility>

namespace vangers::script {
namespace {

class StackGuard {
  public:
	explicit StackGuard(lua_State *state): state_(state), top_(lua_gettop(state)) {}
	~StackGuard() {
		lua_settop(state_, top_);
	}

	StackGuard(const StackGuard &) = delete;
	StackGuard &operator=(const StackGuard &) = delete;

  private:
	lua_State *state_;
	int top_;
};

bool PushRenderer(lua_State *state, const char *function, std::string *error) {
	if (!lua_checkstack(state, 5)) {
		if (error != nullptr) {
			*error = "Lua stack is exhausted";
		}
		return false;
	}
	lua_getglobal(state, "vangers");
	if (!lua_istable(state, -1)) {
		if (error != nullptr) {
			*error = "vangers table is missing";
		}
		return false;
	}
	lua_getfield(state, -1, "ui");
	if (!lua_istable(state, -1)) {
		if (error != nullptr) {
			*error = "vangers.ui table is missing";
		}
		return false;
	}
	lua_getfield(state, -1, "renderer");
	if (!lua_istable(state, -1)) {
		if (error != nullptr) {
			*error = "vangers.ui.renderer is not loaded";
		}
		return false;
	}
	lua_getfield(state, -1, function);
	if (!lua_isfunction(state, -1)) {
		if (error != nullptr) {
			*error = std::string("vangers.ui.renderer.") + function + " is missing";
		}
		return false;
	}
	// Keep only the function on the stack.
	lua_remove(state, -4);
	lua_remove(state, -3);
	lua_remove(state, -2);
	return true;
}

bool GetString(lua_State *state, int index, const char *field, std::string *value) {
	lua_getfield(state, index, field);
	if (!lua_isstring(state, -1)) {
		lua_pop(state, 1);
		return false;
	}
	std::size_t size = 0;
	const char *text = lua_tolstring(state, -1, &size);
	value->assign(text, size);
	lua_pop(state, 1);
	return true;
}

bool GetInteger(lua_State *state, int index, const char *field, int *value) {
	lua_getfield(state, index, field);
	if (!lua_isinteger(state, -1)) {
		lua_pop(state, 1);
		return false;
	}
	*value = static_cast<int>(lua_tointeger(state, -1));
	lua_pop(state, 1);
	return true;
}

bool GetStringArray(
	lua_State *state,
	int index,
	const char *field,
	std::vector<std::string> *value
) {
	lua_getfield(state, index, field);
	if (!lua_istable(state, -1)) {
		lua_pop(state, 1);
		return false;
	}
	const int table = lua_absindex(state, -1);
	const std::size_t count = lua_rawlen(state, table);
	value->clear();
	value->reserve(count);
	for (std::size_t i = 1; i <= count; ++i) {
		lua_rawgeti(state, table, static_cast<lua_Integer>(i));
		if (!lua_isstring(state, -1)) {
			lua_pop(state, 2);
			return false;
		}
		std::size_t size = 0;
		const char *text = lua_tolstring(state, -1, &size);
		value->emplace_back(text, size);
		lua_pop(state, 1);
	}
	lua_pop(state, 1);
	return true;
}

bool GetIntegerArray(
	lua_State *state,
	int index,
	const char *field,
	int *values,
	std::size_t capacity,
	std::size_t *count
) {
	lua_getfield(state, index, field);
	if (!lua_istable(state, -1)) {
		lua_pop(state, 1);
		return false;
	}
	const int table = lua_absindex(state, -1);
	const std::size_t size = lua_rawlen(state, table);
	if (size > capacity) {
		lua_pop(state, 1);
		return false;
	}
	for (std::size_t i = 0; i < size; ++i) {
		lua_rawgeti(state, table, static_cast<lua_Integer>(i + 1));
		if (!lua_isinteger(state, -1)) {
			lua_pop(state, 2);
			return false;
		}
		values[i] = static_cast<int>(lua_tointeger(state, -1));
		lua_pop(state, 1);
	}
	*count = size;
	lua_pop(state, 1);
	return true;
}

bool GetBoolean(lua_State *state, int index, const char *field, bool *value) {
	lua_getfield(state, index, field);
	if (!lua_isboolean(state, -1)) {
		lua_pop(state, 1);
		return false;
	}
	*value = lua_toboolean(state, -1) != 0;
	lua_pop(state, 1);
	return true;
}

bool ReadWidget(lua_State *state, int index, UiWidgetModel *widget, std::string *error) {
	if (!lua_istable(state, index)) {
		if (error != nullptr) {
			*error = "layout widget is not a table";
		}
		return false;
	}
	index = lua_absindex(state, index);
	if (!GetString(state, index, "id", &widget->id) ||
		!GetString(state, index, "kind", &widget->kind) ||
		!GetInteger(state, index, "x", &widget->x) || !GetInteger(state, index, "y", &widget->y) ||
		!GetInteger(state, index, "w", &widget->w) || !GetInteger(state, index, "h", &widget->h)) {
		if (error != nullptr) {
			*error = "layout widget is missing geometry or identity";
		}
		return false;
	}
	if (!GetString(state, index, "label", &widget->label)) {
		widget->label.clear();
	}
	if (!GetString(state, index, "alt_label", &widget->alt_label)) {
		widget->alt_label.clear();
	}
	if (!GetString(state, index, "text", &widget->text)) {
		widget->text.clear();
	}
	if (!GetString(state, index, "action", &widget->action)) {
		widget->action.clear();
	}
	GetInteger(state, index, "font", &widget->font);
	GetInteger(state, index, "terrain", &widget->terrain);
	GetInteger(state, index, "level", &widget->level);
	GetInteger(state, index, "scale", &widget->scale);
	GetInteger(state, index, "max_value", &widget->max_value);
	GetInteger(state, index, "control", &widget->control);
	GetInteger(state, index, "control_slot", &widget->control_slot);
	GetInteger(state, index, "obj_x", &widget->obj_x);
	GetInteger(state, index, "obj_y", &widget->obj_y);
	GetInteger(state, index, "shadow_size", &widget->shadow_size);
	GetInteger(state, index, "space", &widget->space);
	GetInteger(state, index, "bmp_level", &widget->bmp_level);
	GetInteger(state, index, "page_lines", &widget->page_lines);
	GetInteger(state, index, "press_scale", &widget->press_scale);
	if (!GetStringArray(state, index, "files", &widget->files)) {
		widget->files.clear();
	}
	if (!GetStringArray(state, index, "titles", &widget->titles)) {
		widget->titles.clear();
	}
	if (!GetString(state, index, "title_id", &widget->title_id)) {
		widget->title_id.clear();
	}
	if (!GetString(state, index, "file", &widget->file)) {
		widget->file.clear();
	}
	widget->variants.clear();
	lua_getfield(state, index, "variants");
	if (lua_istable(state, -1)) {
		const int variants = lua_absindex(state, -1);
		const std::size_t count = lua_rawlen(state, variants);
		widget->variants.reserve(count);
		for (std::size_t i = 1; i <= count; ++i) {
			lua_rawgeti(state, variants, static_cast<lua_Integer>(i));
			if (!lua_istable(state, -1)) {
				lua_pop(state, 2);
				if (error != nullptr) {
					*error = "layout widget variant is not a table";
				}
				return false;
			}
			const int variant_index = lua_absindex(state, -1);
			UiWidgetVariant variant;
			if (!GetInteger(state, variant_index, "location", &variant.location) ||
				!GetInteger(state, variant_index, "x", &variant.x) ||
				!GetInteger(state, variant_index, "y", &variant.y) ||
				!GetInteger(state, variant_index, "w", &variant.w) ||
				!GetInteger(state, variant_index, "h", &variant.h) ||
				!GetString(state, variant_index, "file", &variant.file)) {
				lua_pop(state, 2);
				if (error != nullptr) {
					*error = "layout widget variant is missing geometry or art";
				}
				return false;
			}
			GetInteger(state, variant_index, "level", &variant.level);
			GetInteger(state, variant_index, "bmp_level", &variant.bmp_level);
			widget->variants.push_back(std::move(variant));
			lua_pop(state, 1);
		}
	} else {
		lua_pop(state, 1);
	}
	if (!GetString(state, index, "legacy_object", &widget->legacy_object)) {
		widget->legacy_object.clear();
	}
	if (!GetString(state, index, "native_object", &widget->native_object)) {
		widget->native_object.clear();
	}
	if (!GetBoolean(state, index, "native_text", &widget->native_text)) {
		widget->native_text = false;
	}
	if (!GetBoolean(state, index, "native_center", &widget->native_center)) {
		widget->native_center = false;
	}
	if (!GetBoolean(state, index, "native_terrain", &widget->native_terrain)) {
		widget->native_terrain = false;
	}
	GetInteger(state, index, "acs_id", &widget->acs_id);
	GetInteger(state, index, "acs_font", &widget->acs_font);
	if (!GetBoolean(state, index, "acs_iscreen_font", &widget->acs_iscreen_font)) {
		widget->acs_iscreen_font = true;
	}
	GetInteger(state, index, "acs_string_len", &widget->acs_string_len);
	GetInteger(state, index, "acs_space", &widget->acs_space);
	if (!GetString(state, index, "acs_align", &widget->acs_align)) {
		widget->acs_align = "center";
	}
	std::size_t acs_color_count = 0;
	if (GetIntegerArray(state, index, "acs_colors", widget->acs_colors, 3, &acs_color_count)) {
		for (std::size_t i = acs_color_count; i < 3; ++i) {
			widget->acs_colors[i] = -1;
		}
	}
	if (!GetString(state, index, "acs_resource", &widget->acs_resource)) {
		widget->acs_resource.clear();
	}
	if (!GetString(state, index, "acs_secondary_resource", &widget->acs_secondary_resource)) {
		widget->acs_secondary_resource.clear();
	}
	GetInteger(state, index, "acs_active_w", &widget->acs_active_w);
	GetInteger(state, index, "acs_active_h", &widget->acs_active_h);
	if (!GetBoolean(state, index, "acs_background", &widget->acs_background)) {
		widget->acs_background = false;
	}
	if (!GetInteger(state, index, "acs_slot", &widget->acs_slot)) {
		widget->acs_slot = -1;
	}
	GetInteger(state, index, "acs_sequence", &widget->acs_sequence);
	GetInteger(state, index, "acs_frame_start", &widget->acs_frame_start);
	GetInteger(state, index, "acs_frame_end", &widget->acs_frame_end);
	GetInteger(state, index, "acs_frame_delta", &widget->acs_frame_delta);
	GetInteger(state, index, "legacy_actint_button", &widget->legacy_actint_button);
	GetInteger(state, index, "legacy_actint_matrix", &widget->legacy_actint_matrix);
	GetInteger(state, index, "legacy_actint_counter", &widget->legacy_actint_counter);
	GetInteger(state, index, "legacy_actint_info_panel", &widget->legacy_actint_info_panel);
	GetInteger(state, index, "legacy_actint_ibs", &widget->legacy_actint_ibs);
	GetInteger(state, index, "legacy_actint_menu", &widget->legacy_actint_menu);
	GetInteger(state, index, "legacy_actint_panel_type", &widget->legacy_actint_panel_type);
	GetInteger(state, index, "legacy_actint_avi", &widget->legacy_actint_avi);
	GetInteger(state, index, "legacy_actint_quest_menu", &widget->legacy_actint_quest_menu);
	GetInteger(state, index, "legacy_actint_prompt", &widget->legacy_actint_prompt);
	GetInteger(state, index, "legacy_actint_indicator", &widget->legacy_actint_indicator);
	GetInteger(state, index, "menu_type", &widget->menu_type);
	GetInteger(state, index, "visible_items", &widget->menu_visible_items);
	if (!GetBoolean(state, index, "menu_range_font", &widget->menu_range_font)) {
		widget->menu_range_font = false;
	}
	if (!GetString(state, index, "menu_bitmap", &widget->menu_bitmap)) {
		widget->menu_bitmap.clear();
	}
	if (!GetString(state, index, "menu_ibs", &widget->menu_ibs)) {
		widget->menu_ibs.clear();
	}
	widget->rows.clear();
	lua_getfield(state, index, "rows");
	if (lua_istable(state, -1)) {
		const int rows = lua_absindex(state, -1);
		const std::size_t count = lua_rawlen(state, rows);
		widget->rows.reserve(count);
		for (std::size_t i = 1; i <= count; ++i) {
			lua_rawgeti(state, rows, static_cast<lua_Integer>(i));
			if (!lua_istable(state, -1)) {
				lua_pop(state, 2);
				if (error != nullptr) {
					*error = "layout menu row is not a table";
				}
				return false;
			}
			const int row_index = lua_absindex(state, -1);
			UiWidgetMenuRow row;
			if (!GetString(state, row_index, "text", &row.text) ||
				!GetString(state, row_index, "label", &row.label) ||
				!GetInteger(state, row_index, "function", &row.function_code)) {
				lua_pop(state, 2);
				if (error != nullptr) {
					*error = "layout menu row is missing text or function";
				}
				return false;
			}
			GetInteger(state, row_index, "submenu", &row.submenu);
			GetInteger(state, row_index, "bitmap_submenu", &row.bitmap_submenu);
			widget->rows.push_back(std::move(row));
			lua_pop(state, 1);
		}
	}
	lua_pop(state, 1);
	if (!GetString(state, index, "align_y", &widget->align_y)) {
		widget->align_y = "top";
	}
	GetInteger(state, index, "align_offs_y", &widget->align_offs_y);
	if (!GetString(state, index, "align", &widget->align)) {
		widget->align = "left";
	}
	GetInteger(state, index, "align_offs", &widget->align_offs);
	GetInteger(state, index, "row_height", &widget->row_height);
	if (!GetBoolean(state, index, "focusable", &widget->focusable)) {
		widget->focusable =
			widget->kind == "button" || widget->kind == "list" || widget->kind == "input";
	}
	if (!GetBoolean(state, index, "visible", &widget->visible)) {
		widget->visible = true;
	}
	return true;
}

bool ReadScreen(lua_State *state, int index, UiScreenModel *screen, std::string *error) {
	if (!lua_istable(state, index)) {
		if (error != nullptr) {
			*error = "renderer did not return a screen table";
		}
		return false;
	}
	index = lua_absindex(state, index);
	if (!GetString(state, index, "name", &screen->name) ||
		!GetInteger(state, index, "width", &screen->width) ||
		!GetInteger(state, index, "height", &screen->height) || screen->width <= 0 ||
		screen->height <= 0) {
		if (error != nullptr) {
			*error = "renderer screen is missing name or size";
		}
		return false;
	}
	GetInteger(state, index, "acs_screen_id", &screen->acs_screen_id);
	GetInteger(state, index, "acs_background_id", &screen->acs_background_id);
	if (!GetString(state, index, "acs_background", &screen->acs_background)) {
		screen->acs_background.clear();
	}
	lua_getfield(state, index, "widgets");
	if (!lua_istable(state, -1)) {
		if (error != nullptr) {
			*error = "renderer screen is missing widgets";
		}
		return false;
	}
	const int widgets = lua_absindex(state, -1);
	const std::size_t count = lua_rawlen(state, widgets);
	screen->widgets.clear();
	screen->widgets.reserve(count);
	for (std::size_t i = 1; i <= count; ++i) {
		lua_rawgeti(state, widgets, static_cast<lua_Integer>(i));
		UiWidgetModel widget;
		if (!ReadWidget(state, -1, &widget, error)) {
			return false;
		}
		screen->widgets.push_back(std::move(widget));
		lua_pop(state, 1);
	}
	lua_pop(state, 1);
	return true;
}

void PushPayload(lua_State *state, const UiActionPayload &payload) {
	lua_createtable(state, 0, 7);
	if (payload.has_index) {
		lua_pushinteger(state, payload.index);
		lua_setfield(state, -2, "index");
	}
	if (payload.has_slot) {
		lua_pushinteger(state, payload.slot);
		lua_setfield(state, -2, "slot");
	}
	if (payload.has_delta) {
		lua_pushinteger(state, payload.delta);
		lua_setfield(state, -2, "delta");
	}
	if (payload.has_name) {
		lua_pushlstring(state, payload.name.data(), payload.name.size());
		lua_setfield(state, -2, "name");
	}
	if (payload.has_has_save) {
		lua_pushboolean(state, payload.has_save ? 1 : 0);
		lua_setfield(state, -2, "has_save");
	}
	if (payload.has_channel) {
		lua_pushlstring(state, payload.channel.data(), payload.channel.size());
		lua_setfield(state, -2, "channel");
	}
	if (payload.has_value) {
		lua_pushinteger(state, payload.value);
		lua_setfield(state, -2, "value");
	}
	if (payload.has_enabled) {
		lua_pushboolean(state, payload.enabled ? 1 : 0);
		lua_setfield(state, -2, "enabled");
	}
}

bool CallModelFunction(
	ScriptEngine &engine,
	const char *function,
	std::string_view name,
	UiScreenModel *screen,
	std::string *error
) {
	lua_State *state = engine.LuaState();
	if (state == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	StackGuard guard(state);
	if (!PushRenderer(state, function, error)) {
		return false;
	}
	lua_pushlstring(state, name.data(), name.size());
	if (!engine.CallWithBudget(1, 2, error)) {
		return false;
	}
	if (lua_isnil(state, -2)) {
		if (error != nullptr) {
			if (lua_isstring(state, -1)) {
				std::size_t size = 0;
				const char *message = lua_tolstring(state, -1, &size);
				error->assign(message, size);
			} else {
				*error = "renderer returned no screen";
			}
		}
		return false;
	}
	return ReadScreen(state, -2, screen, error);
}

} // namespace

const UiWidgetModel *UiScreenModel::Find(std::string_view id) const {
	for (const UiWidgetModel &widget : widgets) {
		if (widget.id == id) {
			return &widget;
		}
	}
	return nullptr;
}

void ApplyUiWidgetVariants(UiScreenModel *screen, int location) {
	if (screen == nullptr) {
		return;
	}
	for (UiWidgetModel &widget : screen->widgets) {
		if (widget.variants.empty()) {
			continue;
		}
		const UiWidgetVariant *match = nullptr;
		for (const UiWidgetVariant &variant : widget.variants) {
			if (variant.location == location) {
				match = &variant;
			}
		}
		if (match == nullptr) {
			// The source screen omits this object in the current location (the
			// shop's mechos sign exists only in l0/l2/l5).
			widget.visible = false;
			continue;
		}
		widget.x = match->x;
		widget.y = match->y;
		widget.w = match->w;
		widget.h = match->h;
		widget.level = match->level;
		widget.bmp_level = match->bmp_level;
		widget.file = match->file;
		widget.visible = true;
	}
}

bool StartUiScreen(
	ScriptEngine &engine,
	std::string_view name,
	UiScreenModel *screen,
	std::string *error
) {
	if (screen == nullptr) {
		if (error != nullptr) {
			*error = "screen output is null";
		}
		return false;
	}
	return CallModelFunction(engine, "start", name, screen, error);
}

bool LoadUiScreen(
	ScriptEngine &engine,
	std::string_view name,
	UiScreenModel *screen,
	std::string *error
) {
	if (screen == nullptr) {
		if (error != nullptr) {
			*error = "screen output is null";
		}
		return false;
	}
	return CallModelFunction(engine, "model", name, screen, error);
}

bool SelectUiLanguage(ScriptEngine &engine, std::string_view language, std::string *error) {
	lua_State *state = engine.LuaState();
	if (state == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	StackGuard guard(state);
	if (!PushRenderer(state, "set_language", error)) {
		return false;
	}
	lua_pushlstring(state, language.data(), language.size());
	if (!engine.CallWithBudget(1, 1, error)) {
		return false;
	}
	if (lua_isnil(state, -1)) {
		if (error != nullptr) {
			*error = "renderer rejected the UI language";
		}
		return false;
	}
	return true;
}

bool LookupUiText(
	ScriptEngine &engine,
	std::string_view key,
	std::string *value,
	std::string *error
) {
	if (value == nullptr) {
		if (error != nullptr) {
			*error = "text output is null";
		}
		return false;
	}
	lua_State *state = engine.LuaState();
	if (state == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	StackGuard guard(state);
	if (!PushRenderer(state, "text", error)) {
		return false;
	}
	lua_pushlstring(state, key.data(), key.size());
	if (!engine.CallWithBudget(1, 1, error)) {
		return false;
	}
	if (!lua_isstring(state, -1)) {
		if (error != nullptr) {
			*error = "renderer returned no text";
		}
		return false;
	}
	std::size_t size = 0;
	const char *text = lua_tolstring(state, -1, &size);
	value->assign(text, size);
	return true;
}

bool ActivateUiAction(
	ScriptEngine &engine,
	std::string_view screen,
	std::string_view action,
	const UiActionPayload &payload,
	UiActionResult *result,
	std::string *error
) {
	if (result == nullptr) {
		if (error != nullptr) {
			*error = "action result output is null";
		}
		return false;
	}
	*result = UiActionResult{};
	lua_State *state = engine.LuaState();
	if (state == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	StackGuard guard(state);
	if (!PushRenderer(state, "activate", error)) {
		return false;
	}
	lua_pushlstring(state, screen.data(), screen.size());
	lua_pushlstring(state, action.data(), action.size());
	PushPayload(state, payload);
	if (!engine.CallWithBudget(3, 2, error)) {
		return false;
	}
	if (lua_isnil(state, -2)) {
		if (error != nullptr) {
			const char *message = lua_tostring(state, -1);
			*error = message != nullptr ? message : "UI action was rejected";
		}
		return false;
	}
	if (!lua_istable(state, -2)) {
		if (error != nullptr) {
			*error = "UI action returned an invalid result";
		}
		return false;
	}
	const int table = lua_absindex(state, -2);
	result->ok = true;
	if (GetBoolean(state, table, "ok", &result->ok) && !result->ok) {
		if (error != nullptr) {
			GetString(state, table, "error", error);
			if (error->empty()) {
				*error = "UI action was rejected";
			}
		}
		return false;
	}
	GetString(state, table, "action", &result->action);
	GetString(state, table, "screen", &result->screen);
	GetString(state, table, "command", &result->command);
	return true;
}

} // namespace vangers::script
