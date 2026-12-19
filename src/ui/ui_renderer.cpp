#include "../legacy/legacy_state.h"
#include "ui_renderer.h"

#include "acs_content.h"
#include "layout_source.h"

#include "global.h"
#include "lang.h"
#include "xgraph.h"
#include "xtcore.h"

#include "actint/aci_evnt.h"
#include "actint/aci_scr.h"
#include "actint/acsconst.h"
#include "actint/actint.h"
#include "actint/layout.h"
#include "iscreen/controls.h"
#include "iscreen/ext_evnt.h"
#include "iscreen/ikeys.h"
#include "iscreen/iscreen.h"
#include "network.h"
#include "iscreen/iscreen_options.h"
#include "iscreen/ivmap.h"
#include "iscreen/iworld.h"
#include "script/live_session.h"
#include "settings/text_encoding.h"
#include "sound/hsound.h"
#include "uvs/live_bridge.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <utility>

void put_map(int x, int y, int sx, int sy);
void acsHandleExtEvent(int code, int data0 = 0, int data1 = 0, int data2 = 0);
void aciShowDialogOverlay(void);
void aciResetDialogOverlay(void);
void acsPrepareSlotName(int id, int slot_num);
void acsPrepareSlotNameInput(int id, int slot_num);
void iPutStr(
	int x,
	int y,
	int fnt,
	unsigned char *str,
	int mode,
	int scale,
	int space,
	int level,
	int hide_mode
);
void i_terrPutStr(
	int x,
	int y,
	int fnt,
	unsigned char *str,
	int mode,
	int scale,
	int space,
	int level,
	int hide_mode,
	int terr
);
void iPutStr2buf(
	int x,
	int y,
	int fnt,
	int bsx,
	int bsy,
	unsigned char *str,
	unsigned char *buf_to,
	int mode,
	int scale,
	int space
);
void scale_buf(int sx, int sy, int sc, unsigned char *p, unsigned char *p1);
void smooth_buf(int sx, int sy, unsigned char *buf, int steps);
int iStrLen(unsigned char *p, int f, int space);
void iregRender(int x0, int y0, int x1, int y1);

namespace vangers::ui {

// A slider owns the real legacy scroller element so the segmented volume bar
// loads and draws exactly like the iscreen original. Only the geometry, value
// and bounds come from the layout/options.
struct LayoutUiRenderer::SliderState {
	iScrollerElement art;
};

// Screens like the credits pages combine scrolling text columns with terrain
// bitmaps and their press animations. The renderer builds real
// iScreenObject/iScreenElement trees for those widgets, so glyph bitmaps,
// terrain blending and the original scale/smooth animation stay identical.
struct LayoutUiRenderer::LegacyWidgetState {
	std::string id;
	bool text = false;
	bool reader = false;
	std::unique_ptr<iScreenObject> object;
	std::string action;
	// Text reader pages: files/titles come from the layout, lines are read
	// from the localized resource and copied into the fixed page slots.
	std::vector<std::string> files;
	std::vector<std::string> titles;
	std::string title_id;
	std::vector<std::string> lines;
	std::vector<iS_StringElement *> page_elements;
	int page_lines = 15;
	int text_index = 0;
	int page = 0;
	// 0 idle, 1 press scale, 2 rise scale, 3 smooth pulse in, 4 pulse out.
	int phase = 0;
	int frames = 0;
};

LayoutUiRenderer::LayoutUiRenderer() = default;
LayoutUiRenderer::~LayoutUiRenderer() = default;

namespace {

constexpr const char *kGameModeWidgetPrefix = "mod_mode_";
constexpr int kGameModePageSize = 4;

bool IsBaseGameModeAction(std::string_view action) {
	return action == "van_war" || action == "mechosoma" || action == "passembloss";
}

std::string TrimMessage(std::string message) {
	for (char &character : message) {
		if (character == '\n' || character == '\r' || character == '\t') {
			character = ' ';
		}
	}
	if (message.size() > 160) {
		message.resize(157);
		message += "...";
	}
	return message;
}

// The legacy text reader kept separate eng/rus directories. Layouts name the
// language-neutral path and the renderer inserts the active catalog folder.
std::string LocalizedTextPath(const std::string &path) {
	constexpr const char *prefix = "resource/iscreen/text/";
	const std::string prefix_text(prefix);
	if (path.rfind(prefix_text, 0) != 0) {
		return path;
	}
	return prefix_text + (lang() == RUSSIAN ? "rus/" : "eng/") + path.substr(prefix_text.size());
}

int LegacyAlignX(const std::string &align) {
	if (align == "center") {
		return ALIGN_CENTER;
	}
	if (align == "right") {
		return ALIGN_R;
	}
	return 0;
}

// Only widgets that can receive input participate in hit testing. Legacy
// labels/panels/text blocks have no events, so they must not block the
// selectable row underneath them.
bool IsAcsWidget(const script::UiWidgetModel &widget) {
	return widget.kind == "acs_input" || widget.kind == "acs_scroller" || widget.kind == "acs_base";
}

bool IsInteractiveWidget(const script::UiWidgetModel &widget) {
	return widget.kind == "button" || widget.kind == "list" || widget.kind == "slider" ||
		   widget.kind == "key" || widget.kind == "image" || widget.kind == "hitbox" ||
		   widget.kind == "input" || IsAcsWidget(widget);
}

// The main-menu bugs are global legacy objects. Only these decorative objects
// are allowed to consume a click before the layout widgets; other global
// objects belong to the legacy screen and must not steal layout input.
bool DecorativeObjectAt(iScreenDispatcher *dispatcher, int x, int y) {
	if (dispatcher == nullptr || dispatcher->ObjHeap == nullptr) {
		return false;
	}
	iScreenObject *object = (iScreenObject *)dispatcher->ObjHeap->last;
	while (object != nullptr) {
		if (object->ID_ptr.rfind("Bug", 0) == 0 && object->CheckXY(x, y)) {
			return true;
		}
		object = (iScreenObject *)object->prev;
	}
	return false;
}

// The original iscreen object size is the rendered string width and font
// height, not the nominal layout box. Expand small boxes to the measured text
// so hover/click work over the whole word (and keep wider layout boxes, which
// the option pages use as comfortable targets).
bool TextWidgetRect(const script::UiWidgetModel &widget, int *x, int *y, int *w, int *h) {
	if (widget.kind != "button" && widget.kind != "key" && widget.kind != "label") {
		return false;
	}
	if (widget.label.empty()) {
		return false;
	}
	const int font = widget.font >= 0 && widget.font < 8 ? widget.font : 1;
	const int space = widget.space >= 0 ? widget.space : 5;
	const auto measure = [font, space](const std::string &text) {
		return iStrLen(
			reinterpret_cast<unsigned char *>(const_cast<char *>(text.c_str())), font, space
		);
	};
	int span = std::max(widget.w, measure(widget.label));
	if (!widget.alt_label.empty()) {
		span = std::max(span, measure(widget.alt_label));
	}
	int left = widget.x + widget.align_offs;
	if (widget.align == "center") {
		left = widget.x + (widget.w - span) / 2 + widget.align_offs;
	} else if (widget.align == "right") {
		left = widget.x + widget.w - span + widget.align_offs;
	}
	const int font_height =
		vangers::legacy::hfont_table() != nullptr && vangers::legacy::hfont_table()[font] != nullptr ? vangers::legacy::hfont_table()[font]->SizeY : widget.h;
	*x = left;
	*y = widget.y;
	*w = span;
	*h = std::max(widget.h, font_height);
	// A few pixels of slack keep the engraved edge of the glyphs clickable.
	// The horizontal slack also covers the cursor hotspot and glyph overhang.
	constexpr int kHitPaddingX = 16;
	constexpr int kHitPaddingY = 4;
	*x -= kHitPaddingX;
	*y -= kHitPaddingY;
	*w += kHitPaddingX * 2;
	*h += kHitPaddingY * 2;
	return true;
}

// Mirrors EV_SMOOTH_OBJECT: integer SmoothTime plus one level per step.
void StartLegacySmooth(iScreenObject *object, int target, int time) {
	if (target == object->SmoothLevel) {
		object->SmoothTime = 0;
		object->SmoothDelta = 0;
	} else {
		object->SmoothTime = time / (target - object->SmoothLevel);
		if (object->SmoothTime < 0) {
			object->SmoothDelta = -1;
			object->SmoothTime = -object->SmoothTime;
		} else {
			object->SmoothDelta = 1;
		}
	}
	object->SmoothCount = object->SmoothTime >> 1;
}

// load_s_text ignored empty lines: every element advances by the screen font
// height plus the object space, so blank lines never produced a gap.
bool ReadTextFileLines(const std::string &path, std::vector<std::string> *lines) {
	XStream stream(0);
	if (!stream.open(path.c_str(), XS_IN)) {
		return false;
	}
	const long size = stream.size();
	if (size < 0) {
		stream.close();
		return false;
	}
	std::vector<char> data(static_cast<std::size_t>(size));
	if (size > 0) {
		stream.read(data.data(), static_cast<unsigned long>(size));
	}
	stream.close();
	std::size_t start = 0;
	for (std::size_t index = 0; index <= data.size(); ++index) {
		if (index < data.size() && data[index] != '\n') {
			continue;
		}
		std::size_t end = index;
		if (end > start && data[end - 1] == '\r') {
			--end;
		}
		if (end > start) {
			lines->emplace_back(data.data() + start, end - start);
		}
		start = index + 1;
	}
	return true;
}

// The intro reader keeps empty lines: iTextData counted newlines and copied
// every entry, including blank ones. The segment after a final newline is not
// a line, matching its data[] array size.
bool ReadTextFileAllLines(const std::string &path, std::vector<std::string> *lines) {
	XStream stream(0);
	if (!stream.open(path.c_str(), XS_IN)) {
		return false;
	}
	const long size = stream.size();
	if (size < 0) {
		stream.close();
		return false;
	}
	std::vector<char> data(static_cast<std::size_t>(size));
	if (size > 0) {
		stream.read(data.data(), static_cast<unsigned long>(size));
	}
	stream.close();
	std::size_t start = 0;
	for (std::size_t index = 0; index <= data.size(); ++index) {
		if (index < data.size() && data[index] != '\n') {
			continue;
		}
		std::size_t end = index;
		if (end > start && data[end - 1] == '\r') {
			--end;
		}
		const bool final_segment = index == data.size();
		if (!(final_segment && end == start)) {
			lines->emplace_back(data.data() + start, end - start);
		}
		start = index + 1;
	}
	return true;
}

bool ResourceExists(const std::string &path) {
	XStream stream(0);
	if (!stream.open(path.c_str(), XS_IN)) {
		return false;
	}
	stream.close();
	return true;
}

bool IsPrintableSlotByte(unsigned char value) {
	return value >= 0x20 && value != 0x7F;
}

std::string CleanSlotText(std::string text) {
	std::string clean;
	clean.reserve(text.size());
	for (unsigned char value : text) {
		if (IsPrintableSlotByte(value)) {
			clean.push_back(static_cast<char>(value));
		}
	}
	while (!clean.empty() && clean.back() == ' ') {
		clean.pop_back();
	}
	return clean;
}

// Terrain-text dissolve used by the layout right-click. The legacy iscreen
// path builds one heightmap buffer for the whole string, scales it, runs
// smooth_buf and writes the result. Keep the original glyph mask so the blur
// fades inside the letters instead of filling their whole bounding box.
void PutSmoothTerrainStr(
	int x,
	int y,
	int font,
	const std::string &text,
	int scale,
	int space,
	int level,
	int terrain,
	int smooth
) {
	if (ivMap == nullptr || vangers::legacy::hfont_table() == nullptr || vangers::legacy::hfont_table()[font] == nullptr) {
		return;
	}
	HFont *font_data = vangers::legacy::hfont_table()[font];
	const int width = std::max(
		1, iStrLen(reinterpret_cast<unsigned char *>(const_cast<char *>(text.c_str())), font, space)
	);
	const int height = std::max(1, static_cast<int>(font_data->SizeY));
	const int size = width * height;
	std::vector<unsigned char> buffer(static_cast<std::size_t>(size), HFONT_NULL_LEVEL);
	std::vector<unsigned char> scaled(static_cast<std::size_t>(size));
	std::vector<unsigned char> blurred(static_cast<std::size_t>(size));
	iPutStr2buf(
		0,
		0,
		font,
		width,
		height,
		reinterpret_cast<unsigned char *>(const_cast<char *>(text.c_str())),
		buffer.data(),
		0,
		256,
		space
	);
	scale_buf(width, height, scale, buffer.data(), scaled.data());
	blurred = scaled;
	smooth_buf(width, height, blurred.data(), smooth);
	unsigned char **lines = ivMap->lineT;
	int index = 0;
	for (int row = 0; row < height; ++row) {
		const int yy = iYCYCL(y + row);
		for (int column = 0; column < width; ++column, ++index) {
			if (scaled[static_cast<std::size_t>(index)] == HFONT_NULL_LEVEL) {
				continue;
			}
			const int xx = iXCYCL(x + column);
			const int value = static_cast<int>(blurred[static_cast<std::size_t>(index)]) -
							  HFONT_NULL_LEVEL + level;
			lines[yy][xx] = static_cast<unsigned char>(std::max(0, value));
			SET_TERRAIN(lines[yy][xx + H_SIZE], terrain << TERRAIN_OFFSET);
		}
	}
}

} // namespace

bool LayoutUiRenderer::Start(std::string *error) {
	Stop();
	script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (session == nullptr) {
		if (error != nullptr) {
			*error = "live scripting session is not running";
		}
		return false;
	}
	engine_ = &session->Engine();
	// The layout screens are authored in the 800x600 iscreen space with no
	// screen offset. A stale offset from a legacy sub-screen used to shift the
	// whole menu horizontally after returning.
	vangers::legacy::screen_offs() = 0;
	vangers::legacy::screen_offs_delta() = 0;
	if (vangers::legacy::iscreen_dispatcher() != nullptr && vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		vangers::legacy::iscreen_dispatcher()->end_event();
	}
	// The catalog is bilingual; pick the same language the legacy iscreen
	// strings use before the first screen resolves its labels. An older mod
	// renderer without set_language keeps the English defaults instead of
	// disabling the whole layout UI.
	const char *language = lang() == RUSSIAN ? "ru" : "en";
	std::string language_error;
	script::SelectUiLanguage(*engine_, language, &language_error);
	LoadDynamicLabels();
	if (ivMap != nullptr) {
		// iQuantFirst draws the legacy menu into the heightmap. Reload the
		// original terrain lines so every layout screen starts from the same
		// background and old labels cannot leak into the next screen.
		ivMap->accept(0, 599);
		CaptureBackground();
	}
	if (!LoadScreen("main_menu", error)) {
		engine_ = nullptr;
		return false;
	}
	// The renderer replaces the menu event loop, so the legacy cursor must be
	// visible even before the RTO re-enters the menu.
	XGR_MouseShow();
	active_ = true;
	return true;
}

bool LayoutUiRenderer::StartEscave(
	std::string_view screen_name,
	std::string *error,
	bool draw_global_objects,
	bool native_page
) {
	Stop();
	script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (session == nullptr) {
		if (error != nullptr) {
			*error = "live scripting session is not running";
		}
		return false;
	}
	if (vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr) {
		if (error != nullptr) {
			*error = "escave screen is not ready";
		}
		return false;
	}
	engine_ = &session->Engine();
	escave_shop_page_ = screen_name == "escave_shop_chrome";
	escave_draw_globals_ = draw_global_objects;
	native_page_ = native_page;
	if (vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		vangers::legacy::iscreen_dispatcher()->end_event();
	}
	const char *language = lang() == RUSSIAN ? "ru" : "en";
	std::string language_error;
	script::SelectUiLanguage(*engine_, language, &language_error);
	LoadDynamicLabels();
	if (!script::StartUiScreen(*engine_, screen_name, &screen_, error)) {
		engine_ = nullptr;
		return false;
	}
	// Lua catalogs are UTF-8; the iscreen font/measure helpers take CP866.
	// Menu screens pass through LoadScreen(), but the escave pages load their
	// model directly so the conversion has to happen here as well.
	for (script::UiWidgetModel &widget : screen_.widgets) {
		if (!widget.label.empty()) {
			widget.label = settings::utf8_to_cp866(widget.label);
		}
		if (!widget.alt_label.empty()) {
			widget.alt_label = settings::utf8_to_cp866(widget.alt_label);
		}
	}
	if (draw_global_objects) {
		MergeMenuDecorations();
	}
	escave_screen_ = static_cast<iScreen *>(vangers::legacy::iscreen_dispatcher()->curScr);
	escave_offset_ = escave_screen_->ScreenOffs;
	// Keep the page's world offset: the native screen objects and hit testing
	// both use it. Identification is at 0, the network/server pages are at the
	// 800 page offset, and the in-world shop likewise lives at 800.
	vangers::legacy::screen_offs() = escave_offset_;
	vangers::legacy::screen_offs_delta() = 0;
	script::ApplyUiWidgetVariants(&screen_, location_);
	if (ivMap != nullptr && !escave_shop_page_) {
		// Full pages are repainted from the map each frame. The shop keeps the
		// live ActInt frame (AVI/matrices), so its background is not captured.
		ivMap->accept(0, 599);
		CaptureBackground();
		// The native objects also keep their own background copies for putfon.
		// Capture them from the same clean map; otherwise a page opened from a
		// different screen would restore the previous screen's text inside its
		// own bounding boxes.
		escave_screen_->getfon();
	}
	BuildLegacyWidgets();
	LoadSliders();
	RebuildFocus();
	XGR_MouseShow();
	escave_mode_ = true;
	active_ = true;
	// Mouse wheel input updates XGR_MouseObj.PosZ from the SDL event filter
	// even while the native page is active; do not replay an older wheel turn
	// as a page scroll on the first frame of the new screen.
	last_wheel_ = XGR_MouseObj.PosZ;
	return true;
}

void LayoutUiRenderer::SetGameModeRows(std::vector<LayoutGameModeRow> rows) {
	bool same = rows.size() == game_mode_rows_.size();
	if (same) {
		for (std::size_t index = 0; index < rows.size(); ++index) {
			if (rows[index].name != game_mode_rows_[index].name ||
				rows[index].title != game_mode_rows_[index].title) {
				same = false;
				break;
			}
		}
	}
	if (same) {
		return;
	}
	game_mode_rows_ = std::move(rows);
	game_mode_page_ = 0;
	game_mode_focus_.clear();
	game_mode_scales_.clear();
	game_mode_press_id_.clear();
	game_mode_press_action_.clear();
	game_mode_press_frames_ = 0;
	game_mode_press_ready_ = false;
	RebuildGameModeWidgets();
	if (!game_mode_rows_.empty()) {
		for (const std::string &id : GameModeItemIds()) {
			game_mode_scales_[id] =
				id == game_mode_focus_ ? 256 : I_UNSELECT_SCALE;
		}
	}
	SyncNativeGameModeSelection();
}

std::vector<std::string> LayoutUiRenderer::BaseGameModeIds() const {
	std::vector<std::string> ids;
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (IsBaseGameModeAction(widget.action)) {
			ids.push_back(widget.id);
		}
	}
	std::sort(ids.begin(), ids.end(), [this](const std::string &left, const std::string &right) {
		const script::UiWidgetModel *a = screen_.Find(left);
		const script::UiWidgetModel *b = screen_.Find(right);
		if (a == nullptr || b == nullptr) {
			return left < right;
		}
		if (a->y != b->y) {
			return a->y < b->y;
		}
		return a->id < b->id;
	});
	return ids;
}

std::vector<std::string> LayoutUiRenderer::GameModeItemIds() const {
	std::vector<std::string> ids = BaseGameModeIds();
	ids.reserve(ids.size() + game_mode_rows_.size());
	for (const LayoutGameModeRow &row : game_mode_rows_) {
		ids.push_back(std::string(kGameModeWidgetPrefix) + row.name);
	}
	return ids;
}

void LayoutUiRenderer::SyncNativeGameModeSelection() {
	if (escave_screen_ == nullptr || screen_.name != "server_select_game") {
		return;
	}
	const std::vector<std::string> base_ids = BaseGameModeIds();
	const bool unified = !game_mode_rows_.empty();
	if (!unified) {
		bool any_selected = false;
		for (const std::string &id : base_ids) {
			const script::UiWidgetModel *widget = screen_.Find(id);
			if (widget == nullptr || widget->native_object.empty()) {
				continue;
			}
			auto *object = static_cast<iScreenObject *>(
				escave_screen_->get_object(widget->native_object.c_str())
			);
			if (object == nullptr) {
				continue;
			}
			object->flags &= ~OBJ_LOCKED;
			if ((object->flags & OBJ_SELECTED) != 0) {
				any_selected = true;
			}
		}
		if (!any_selected && !base_ids.empty()) {
			const script::UiWidgetModel *widget = screen_.Find(base_ids.front());
			if (widget != nullptr && !widget->native_object.empty()) {
				auto *object = static_cast<iScreenObject *>(
					escave_screen_->get_object(widget->native_object.c_str())
				);
				if (object != nullptr && (object->flags & OBJ_SELECTABLE) != 0) {
					object->flags |= OBJ_SELECTED;
					object->curHeightScale = 256;
					escave_screen_->curObj = object;
				}
			}
		}
		return;
	}
	iScreenObject *first_base = nullptr;
	for (const std::string &id : base_ids) {
		const script::UiWidgetModel *widget = screen_.Find(id);
		if (widget == nullptr || widget->native_object.empty()) {
			continue;
		}
		auto *object = static_cast<iScreenObject *>(
			escave_screen_->get_object(widget->native_object.c_str())
		);
		if (object == nullptr) {
			continue;
		}
		if (first_base == nullptr) {
			first_base = object;
		}
		// Unified rows are owned by the layout, including hover and press
		// animation. Lock the native base objects so a legacy -3 hover event
		// or a stale queued event cannot select/animate a second row behind
		// the shared layout focus.
		object->flags |= OBJ_LOCKED;
		object->flags &= ~OBJ_SELECTED;
		if ((object->flags & OBJ_SELECTABLE) != 0) {
			object->curHeightScale = I_UNSELECT_SCALE;
		}
		object->SmoothLevel = 0;
	}
	if (first_base != nullptr) {
		escave_screen_->curObj = first_base;
	}
}

void LayoutUiRenderer::RebuildGameModeWidgets() {
	constexpr int kRowHeight = 50;

	screen_.widgets.erase(
		std::remove_if(
			screen_.widgets.begin(),
			screen_.widgets.end(),
			[](const script::UiWidgetModel &widget) {
				return widget.id.rfind(kGameModeWidgetPrefix, 0) == 0;
			}
		),
		screen_.widgets.end()
	);
	const std::vector<std::string> base_ids = BaseGameModeIds();
	if (game_mode_rows_.empty()) {
		for (script::UiWidgetModel &widget : screen_.widgets) {
			if (IsBaseGameModeAction(widget.action)) {
				widget.visible = true;
			}
		}
		game_mode_page_ = 0;
		return;
	}
	// Built-in modes and mod modes share one ordered page list. The fixed base
	// widgets keep their native coordinates for page 0 (slots 0..2); mod rows
	// use the remaining slots and the same geometry/style on every page.
	const int base_count = static_cast<int>(base_ids.size());
	const int total_count = base_count + static_cast<int>(game_mode_rows_.size());
	auto overlaps_back = [this](int y, int h) {
		for (const script::UiWidgetModel &widget : screen_.widgets) {
			if (widget.id != "back" || !widget.visible) {
				continue;
			}
			if (widget.x < 800 && widget.x + widget.w > 0 && y < widget.y + widget.h &&
				widget.y < y + h) {
				return true;
			}
		}
		return false;
	};
	std::array<int, kGameModePageSize> slot_y{};
	int slot_count = 0;
	for (int y = 170; y + 32 <= 600 && slot_count < kGameModePageSize; y += kRowHeight) {
		if (overlaps_back(y, 32)) {
			continue;
		}
		slot_y[static_cast<std::size_t>(slot_count++)] = y;
	}
	if (slot_count == 0) {
		return;
	}
	const int page_size = slot_count;
	const int pages = (total_count + page_size - 1) / page_size;
	game_mode_page_ = ((game_mode_page_ % pages) + pages) % pages;
	const int start = game_mode_page_ * page_size;
	const int end = std::min(total_count, start + page_size);
	for (int index = 0; index < base_count; ++index) {
		const script::UiWidgetModel *base = screen_.Find(base_ids[static_cast<std::size_t>(index)]);
		if (base == nullptr) {
			continue;
		}
		for (script::UiWidgetModel &widget : screen_.widgets) {
			if (widget.id == base->id) {
				// Only page 0 has slots for the base modes; they stay at the
				// native y positions that match slot_y[0..base_count-1].
				widget.visible = game_mode_page_ == 0 && index >= start && index < end;
				break;
			}
		}
	}
	for (int slot = 0; slot < slot_count; ++slot) {
		const int item = start + slot;
		if (item >= total_count) {
			break;
		}
		if (item < base_count) {
			continue;
		}
		const int row_index = item - base_count;
		const LayoutGameModeRow &row = game_mode_rows_[static_cast<std::size_t>(row_index)];
		script::UiWidgetModel widget;
		widget.id = std::string(kGameModeWidgetPrefix) + row.name;
		widget.kind = "hitbox";
		widget.x = 0;
		widget.y = slot_y[static_cast<std::size_t>(slot)];
		widget.w = 800;
		widget.h = 32;
		widget.label = settings::utf8_to_cp866(row.title.empty() ? row.name : row.title);
		widget.text = widget.label;
		widget.action = "select_mode:" + row.name;
		widget.font = 0;
		widget.terrain = 2;
		widget.level = 150;
		widget.align = "center";
		widget.focusable = false;
		screen_.widgets.push_back(std::move(widget));
	}
	const std::vector<std::string> item_ids = GameModeItemIds();
	bool focus_visible = false;
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.id == game_mode_focus_ && widget.visible) {
			focus_visible = true;
			break;
		}
	}
	if (!focus_visible && !item_ids.empty()) {
		game_mode_focus_ = item_ids[static_cast<std::size_t>(std::min(start, total_count - 1))];
	}
	if (pages > 1) {
		int footer_y = slot_y[static_cast<std::size_t>(slot_count - 1)] + kRowHeight;
		while (overlaps_back(footer_y, 32) && footer_y + 32 + kRowHeight <= 600) {
			footer_y += kRowHeight;
		}
		auto add_control = [this, footer_y](
							   const std::string &id,
							   const std::string &label,
							   const std::string &action,
							   int x,
							   int width
						   ) {
			script::UiWidgetModel control;
			control.id = std::string(kGameModeWidgetPrefix) + id;
			control.kind = "hitbox";
			control.x = x;
			control.y = footer_y;
			control.w = width;
			control.h = 32;
			control.label = label;
			control.text = label;
			control.action = action;
			control.font = 0;
			control.terrain = 2;
			control.level = 150;
			control.align = "center";
			control.focusable = false;
			screen_.widgets.push_back(std::move(control));
		};
		add_control("prev", "Prev", "select_mode_page:-1", 80, 240);
		add_control("more", "More...", "select_mode_page:1", 480, 240);
		script::UiWidgetModel page_label;
		page_label.id = std::string(kGameModeWidgetPrefix) + "page_label";
		page_label.kind = "label";
		page_label.x = 320;
		page_label.y = footer_y;
		page_label.w = 160;
		page_label.h = 32;
		page_label.label =
			std::to_string(game_mode_page_ + 1) + "/" + std::to_string(pages);
		page_label.text = page_label.label;
		page_label.font = 0;
		page_label.terrain = 2;
		page_label.level = 150;
		page_label.align = "center";
		page_label.focusable = false;
		screen_.widgets.push_back(std::move(page_label));
	}
}

bool LayoutUiRenderer::FocusGameModeItem(const std::string &id) {
	if (game_mode_rows_.empty() || !game_mode_press_id_.empty()) {
		return false;
	}
	const std::vector<std::string> items = GameModeItemIds();
	const auto found = std::find(items.begin(), items.end(), id);
	if (found == items.end()) {
		return false;
	}
	if (game_mode_focus_ == id) {
		return true;
	}
	const int index = static_cast<int>(std::distance(items.begin(), found));
	game_mode_focus_ = id;
	const int page = index / kGameModePageSize;
	if (page != game_mode_page_) {
		game_mode_page_ = page;
		RebuildGameModeWidgets();
	}
	if (game_mode_scales_.find(id) == game_mode_scales_.end()) {
		game_mode_scales_[id] = I_UNSELECT_SCALE;
	}
	SyncNativeGameModeSelection();
	RebuildFocus();
	PlaySelectSound();
	return true;
}

void LayoutUiRenderer::BeginGameModePress(const std::string &action) {
	if (game_mode_rows_.empty() || game_mode_focus_.empty() || !game_mode_press_id_.empty()) {
		return;
	}
	if (game_mode_scales_.find(game_mode_focus_) == game_mode_scales_.end()) {
		game_mode_scales_[game_mode_focus_] = 256;
	}
	game_mode_press_id_ = game_mode_focus_;
	game_mode_press_action_ = action;
	game_mode_press_frames_ = 7;
	game_mode_press_ready_ = false;
}

void LayoutUiRenderer::ActivateUnifiedGameModeAction(const std::string &action) {
	ActivateAction(action, script::UiActionPayload{}, false);
}

void LayoutUiRenderer::CompleteGameModePressIfReady() {
	if (!game_mode_press_ready_) {
		return;
	}
	const std::string action = game_mode_press_action_;
	game_mode_press_ready_ = false;
	game_mode_press_id_.clear();
	game_mode_press_action_.clear();
	game_mode_press_frames_ = 0;
	ActivateUnifiedGameModeAction(action);
}

void LayoutUiRenderer::AdvanceGameModeAnimations() {
	if (game_mode_rows_.empty()) {
		return;
	}
	constexpr int kStep = 73;
	const bool pressing = !game_mode_press_id_.empty();
	for (auto &entry : game_mode_scales_) {
		const int target =
			(!pressing && entry.first == game_mode_focus_) ? 256 : I_UNSELECT_SCALE;
		if (entry.second < target) {
			entry.second = std::min(target, entry.second + kStep);
		} else if (entry.second > target) {
			entry.second = std::max(target, entry.second - kStep);
		}
	}
	if (pressing) {
		if (game_mode_press_frames_ > 0) {
			--game_mode_press_frames_;
		}
		const auto pressed = game_mode_scales_.find(game_mode_press_id_);
		if (game_mode_press_frames_ <= 0 &&
			(pressed == game_mode_scales_.end() || pressed->second <= I_UNSELECT_SCALE)) {
			game_mode_press_ready_ = true;
		}
	}
}

void LayoutUiRenderer::FocusGameMode(int delta) {
	if (game_mode_rows_.empty() || delta == 0) {
		return;
	}
	const std::vector<std::string> items = GameModeItemIds();
	if (items.empty()) {
		return;
	}
	const int count = static_cast<int>(items.size());
	int current = -1;
	for (int index = 0; index < count; ++index) {
		if (game_mode_focus_ == items[static_cast<std::size_t>(index)]) {
			current = index;
			break;
		}
	}
	if (current < 0) {
		current = delta > 0 ? -1 : 0;
	}
	current = (current + delta + count) % count;
	FocusGameModeItem(items[static_cast<std::size_t>(current)]);
}

void LayoutUiRenderer::ChangeGameModePage(int delta) {
	if (game_mode_rows_.empty() || delta == 0 || !game_mode_press_id_.empty()) {
		return;
	}
	const int total_count =
		static_cast<int>(BaseGameModeIds().size()) + static_cast<int>(game_mode_rows_.size());
	const int pages = (total_count + kGameModePageSize - 1) / kGameModePageSize;
	if (pages <= 1) {
		return;
	}
	game_mode_page_ += delta;
	RebuildGameModeWidgets();
	SyncNativeGameModeSelection();
	RebuildFocus();
}

bool LayoutUiRenderer::StartResults(std::string_view screen_name, std::string *error) {
	// The results pages are ordinary iscreen pages with live row strings, so
	// they use the same background capture/resting-layout/native-event path as
	// the network row maps.
	const bool layout_drawn = std::getenv("VANGERS_UI_TEST_NATIVE_PAGE") == nullptr;
	if (!StartEscave(screen_name, error, false, layout_drawn)) {
		return false;
	}
	results_mode_ = true;
	results_screen_ = escave_screen_;
	results_offset_ = escave_offset_;
	return true;
}

void LayoutUiRenderer::QuantResults(iScreen *current) {
	if (!ResultsActive()) {
		return;
	}
	if (current == nullptr || current != results_screen_) {
		Stop();
		return;
	}
	QuantEscave();
}

bool LayoutUiRenderer::StartPause(std::string *error) {
	Stop();
	script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (vangers::legacy::screen_dispatcher() == nullptr) {
		if (error != nullptr) {
			*error = "ActInt pause screen is not ready";
		}
		return false;
	}

	const int pause_screen_id = vangers::legacy::screen_dispatcher()->curScrID != 0
									? vangers::legacy::screen_dispatcher()->curScrID
									: (vangers::legacy::screen_dispatcher()->curScr != nullptr ? vangers::legacy::screen_dispatcher()->curScr->ID : 0);
	const char *layout_name = pause_screen_id == 1 ? "pause_game" : "pause";
	if (session != nullptr) {
		engine_ = &session->Engine();
		const char *language = lang() == RUSSIAN ? "ru" : "en";
		std::string language_error;
		script::SelectUiLanguage(*engine_, language, &language_error);
		LoadDynamicLabels();
		if (!script::StartUiScreen(*engine_, layout_name, &screen_, error)) {
			engine_ = nullptr;
			return false;
		}
	} else {
		// Scripting-off fallback: read the same layout source without Lua.
		engine_ = nullptr;
		LoadDynamicLabels();
		const std::string path = LayoutSourceRoot() + "/ui/layouts/" + layout_name + ".lua";
		if (!LoadLayoutSource(path, lang() == RUSSIAN, &screen_, error)) {
			return false;
		}
	}

	if (!BuildAcsScreen(screen_, &pause_screen_, error)) {
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	}
	// The in-game 640x480 pause is centered in the window by the legacy ACS
	// path. Reproduce that offset for both the resources and the objects.
	if (pause_screen_id == 1 && vangers::legacy::act_int_dispatcher() != nullptr && (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) == 0) {
		const int dx = (XGR_MAXX - 640) / 2;
		const int dy = (XGR_MAXY - 480) / 2;
		pause_screen_->ChangeCoords(dx, dy);
		for (auto *object = static_cast<aciScreenObject *>(pause_screen_->objList->fPtr);
			object != nullptr;
			object = static_cast<aciScreenObject *>(object->next)) {
			object->PosX += dx;
			object->PosY += dy;
		}
	}
	pause_previous_screen_ = vangers::legacy::screen_dispatcher()->curScr;
	vangers::legacy::screen_dispatcher()->curScr = pause_screen_;
	pause_objects_.clear();

	auto fail = [&](const std::string &message) {
		if (error != nullptr) {
			*error = message;
		}
		if (vangers::legacy::screen_dispatcher() != nullptr && vangers::legacy::screen_dispatcher()->curScr == pause_screen_) {
			vangers::legacy::screen_dispatcher()->curScr = pause_previous_screen_;
		}
		FreeAcsScreen(pause_screen_);
		pause_screen_ = nullptr;
		pause_previous_screen_ = nullptr;
		pause_objects_.clear();
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	};

	for (script::UiWidgetModel &widget : screen_.widgets) {
		if (!IsAcsWidget(widget)) {
			continue;
		}
		aciScreenObject *object = pause_screen_->GetObject(widget.acs_id);
		if (object == nullptr) {
			return fail("pause ACS object not found: " + std::to_string(widget.acs_id));
		}
		widget.x = object->PosX;
		widget.y = object->PosY;
		widget.w = object->SizeX;
		widget.h = object->SizeY;
		pause_objects_[widget.id] = object;
	}
	if (pause_objects_.empty()) {
		return fail("pause layout has no ACS objects");
	}
	pause_capture_pending_ = true;

	// The native pause screen initializes some state from a delayed startup
	// event (music volume starts at timer tick 1). The layout path does not run
	// the ACS event machine, so apply the same initialization explicitly.
	acsHandleExtEvent(ACS_INIT_SOUND_MODE);
	acsHandleExtEvent(ACS_INIT_MUSIC_MODE);
	acsHandleExtEvent(ACS_INIT_TUTORIAL_MODE);
	acsHandleExtEvent(ACS_INIT_AUTORUN_MODE);
	acsHandleExtEvent(ACS_INIT_SOUND_VOLUME);
	acsHandleExtEvent(ACS_INIT_MUSIC_VOLUME);

	pause_mode_ = true;
	active_ = true;
	return true;
}

bool LayoutUiRenderer::StartSave(std::string *error) {
	Stop();
	script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (vangers::legacy::screen_dispatcher() == nullptr) {
		if (error != nullptr) {
			*error = "ActInt save screen is not ready";
		}
		return false;
	}

	const int save_screen_id = vangers::legacy::screen_dispatcher()->curScrID != 0
								   ? vangers::legacy::screen_dispatcher()->curScrID
								   : (vangers::legacy::screen_dispatcher()->curScr != nullptr ? vangers::legacy::screen_dispatcher()->curScr->ID : 0);
	const char *layout_name =
		save_screen_id == 4 ? "save_scr01" : (save_screen_id == 5 ? "save_scr02" : "save");
	if (session != nullptr) {
		engine_ = &session->Engine();
		const char *language = lang() == RUSSIAN ? "ru" : "en";
		std::string language_error;
		script::SelectUiLanguage(*engine_, language, &language_error);
		LoadDynamicLabels();
		if (!script::StartUiScreen(*engine_, layout_name, &screen_, error)) {
			engine_ = nullptr;
			return false;
		}
	} else {
		// Scripting-off fallback: read the same layout source without Lua.
		engine_ = nullptr;
		LoadDynamicLabels();
		const std::string path = LayoutSourceRoot() + "/ui/layouts/" + layout_name + ".lua";
		if (!LoadLayoutSource(path, lang() == RUSSIAN, &screen_, error)) {
			return false;
		}
	}
	if (!BuildAcsScreen(screen_, &save_screen_, error)) {
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	}
	if (vangers::legacy::act_int_dispatcher() != nullptr && (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) == 0) {
		const int dx = (XGR_MAXX - 640) / 2;
		const int dy = (XGR_MAXY - 480) / 2;
		save_screen_->ChangeCoords(dx, dy);
		for (auto *object = static_cast<aciScreenObject *>(save_screen_->objList->fPtr);
			object != nullptr;
			object = static_cast<aciScreenObject *>(object->next)) {
			object->PosX += dx;
			object->PosY += dy;
		}
	}
	save_previous_screen_ = vangers::legacy::screen_dispatcher()->curScr;
	vangers::legacy::screen_dispatcher()->curScr = save_screen_;
	save_mode_ = true;

	auto fail = [&](const std::string &message) {
		if (error != nullptr) {
			*error = message;
		}
		save_mode_ = false;
		if (vangers::legacy::screen_dispatcher() != nullptr) {
			if (vangers::legacy::screen_dispatcher()->activeInput != nullptr && vangers::legacy::screen_dispatcher()->curScr == save_screen_) {
				vangers::legacy::screen_dispatcher()->CancelInput();
			}
			if (vangers::legacy::screen_dispatcher()->curScr == save_screen_) {
				vangers::legacy::screen_dispatcher()->curScr = save_previous_screen_;
			}
		}
		FreeAcsScreen(save_screen_);
		save_screen_ = nullptr;
		save_previous_screen_ = nullptr;
		save_objects_.clear();
		save_slots_.clear();
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	};

	// Resolve -1 frame limits now that the built screen is the current one:
	// aciScreenObject::prepare asks the dispatcher for the resource.
	for (auto *object = static_cast<aciScreenObject *>(save_screen_->objList->fPtr);
		object != nullptr;
		object = static_cast<aciScreenObject *>(object->next)) {
		object->init();
		object->prepare();
	}

	save_objects_.clear();
	save_slots_.clear();
	for (script::UiWidgetModel &widget : screen_.widgets) {
		if (!IsAcsWidget(widget)) {
			continue;
		}
		aciScreenObject *object = save_screen_->GetObject(widget.acs_id);
		if (object == nullptr) {
			return fail("save ACS object not found: " + std::to_string(widget.acs_id));
		}
		widget.x = object->PosX;
		widget.y = object->PosY;
		widget.w = object->SizeX;
		widget.h = object->SizeY;
		save_objects_[widget.id] = object;
		if (widget.acs_slot >= 0) {
			save_slots_[widget.acs_slot] = object;
		}
	}
	if (save_objects_.empty()) {
		return fail("save layout has no ACS objects");
	}

	// Startup events of the original screen load each slot name from
	// savegame/saveNN.dat; the first quant then starts editing slot 0.
	for (int slot = 0; slot < ACS_NUM_SLOTS; ++slot) {
		acsPrepareSlotName(ACS_SAVE_SLOT0 + slot, slot);
	}
	BeginSaveSlot(0);
	save_capture_pending_ = true;
	save_caret_timer_ = 0;
	active_ = true;
	return true;
}

namespace {} // namespace

bool LayoutUiRenderer::StartInventory(std::string *error) {
	Stop();
	script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (session == nullptr || vangers::legacy::act_int_dispatcher() == nullptr) {
		if (error != nullptr) {
			*error = "live scripting or ActInt is not running";
		}
		return false;
	}
	engine_ = &session->Engine();
	const char *language = lang() == RUSSIAN ? "ru" : "en";
	std::string language_error;
	script::SelectUiLanguage(*engine_, language, &language_error);
	LoadDynamicLabels();
	if (!script::StartUiScreen(*engine_, "inventory", &screen_, error)) {
		engine_ = nullptr;
		return false;
	}
	if (vangers::legacy::act_int_dispatcher()->curMode != AS_INV_MODE) {
		if (error != nullptr) {
			*error = "ActInt inventory mode is not active";
		}
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	}
	inventory_mode_ = true;
	active_ = true;
	return true;
}

bool LayoutUiRenderer::HandleInventoryClick(int x, int y) {
	for (auto widget = screen_.widgets.rbegin(); widget != screen_.widgets.rend(); ++widget) {
		if (widget->kind != "panel" || widget->action.empty()) {
			continue;
		}
		if (x < widget->x || y < widget->y || x >= widget->x + widget->w ||
			y >= widget->y + widget->h) {
			continue;
		}
		// The layout validates the named action; KeyQuant still runs the
		// original press/smooth event and the native button event.
		ActivateAction(widget->action, script::UiActionPayload{}, false);
		return true;
	}
	return false;
}

void LayoutUiRenderer::QuantInventory() {
	if (!inventory_mode_ || vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	if (vangers::legacy::act_int_dispatcher()->curMode != AS_INV_MODE || (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) != 0) {
		Stop();
		return;
	}
	if ((vangers::legacy::act_int_dispatcher()->flags & aMS_LEFT_PRESS) != 0) {
		HandleInventoryClick(vangers::legacy::mouse_x(), vangers::legacy::mouse_y());
	}
}

void LayoutUiRenderer::InventoryActivateForTest(std::string_view id) {
	if (!inventory_mode_) {
		return;
	}
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.id != id) {
			continue;
		}
		if (!widget.action.empty()) {
			ActivateAction(widget.action, script::UiActionPayload{}, false);
		}
		vangers::legacy::mouse_x() = widget.x + widget.w / 2;
		vangers::legacy::mouse_y() = widget.y + widget.h / 2;
		vangers::legacy::act_int_dispatcher()->flags |= aMS_LEFT_PRESS;
		return;
	}
}

void LayoutUiRenderer::InventoryClickForTest(int x, int y) {
	if (!inventory_mode_) {
		return;
	}
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;
	vangers::legacy::act_int_dispatcher()->flags |= aMS_LEFT_PRESS;
	HandleInventoryClick(x, y);
}

namespace {

InfoPanel *FindActIntInfoPanel(int type) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return nullptr;
	}
	auto scan = [type](iList *list) -> InfoPanel * {
		if (list == nullptr) {
			return nullptr;
		}
		InfoPanel *panel = static_cast<InfoPanel *>(list->last);
		while (panel != nullptr) {
			if (panel->type == type && panel->SizeX > 0 && panel->SizeY > 0) {
				return panel;
			}
			panel = static_cast<InfoPanel *>(panel->prev);
		}
		return nullptr;
	};
	if (InfoPanel *panel = scan(vangers::legacy::act_int_dispatcher()->i_infoPanels)) {
		return panel;
	}
	return scan(vangers::legacy::act_int_dispatcher()->infoPanels);
}

// ActInt keeps two menu lists: the surface menus and the iscreen-owner menus.
// The layout describes the menu by its native type, so look in both lists.
fncMenu *FindActIntMenu(int type) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return nullptr;
	}
	auto scan = [type](iList *list) -> fncMenu * {
		if (list == nullptr) {
			return nullptr;
		}
		fncMenu *menu = static_cast<fncMenu *>(list->last);
		while (menu != nullptr) {
			if (menu->type == type) {
				return menu;
			}
			menu = static_cast<fncMenu *>(menu->prev);
		}
		return nullptr;
	};
	if (fncMenu *menu = scan(vangers::legacy::act_int_dispatcher()->menuList)) {
		return menu;
	}
	return scan(vangers::legacy::act_int_dispatcher()->i_menuList);
}

} // namespace

bool LayoutUiRenderer::StartShopActInt(std::string *error) {
	Stop();
	script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (session == nullptr || vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher() == nullptr) {
		if (error != nullptr) {
			*error = "live scripting, ActInt or iscreen is not running";
		}
		return false;
	}
	engine_ = &session->Engine();
	const char *language = lang() == RUSSIAN ? "ru" : "en";
	std::string language_error;
	script::SelectUiLanguage(*engine_, language, &language_error);
	LoadDynamicLabels();
	if (!script::StartUiScreen(*engine_, "shop_actint", &screen_, error)) {
		engine_ = nullptr;
		return false;
	}
	if ((vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE) == 0 || vangers::legacy::iscreen_dispatcher()->curScr == nullptr ||
		vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != 800) {
		if (error != nullptr) {
			*error = "ActInt shop overlay is not ready";
		}
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	}
	shop_actint_mode_ = true;
	active_ = true;
	return true;
}

void LayoutUiRenderer::QuantShopActInt() {
	if (!shop_actint_mode_ || vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher() == nullptr) {
		return;
	}
	if ((vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE) == 0 || vangers::legacy::iscreen_dispatcher()->curScr == nullptr ||
		vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != 800) {
		Stop();
	}
}

bool LayoutUiRenderer::StartDialogActInt(std::string *error) {
	Stop();
	script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (session == nullptr || vangers::legacy::act_int_dispatcher() == nullptr) {
		if (error != nullptr) {
			*error = "live scripting or ActInt is not running";
		}
		return false;
	}
	engine_ = &session->Engine();
	const char *language = lang() == RUSSIAN ? "ru" : "en";
	std::string language_error;
	script::SelectUiLanguage(*engine_, language, &language_error);
	LoadDynamicLabels();
	if (!script::StartUiScreen(*engine_, "dialog_actint", &screen_, error)) {
		engine_ = nullptr;
		return false;
	}
	if (vangers::legacy::act_int_dispatcher()->qMenu == nullptr || vangers::legacy::act_int_dispatcher()->qMenu->data == nullptr ||
		FindActIntInfoPanel(2) == nullptr) {
		if (error != nullptr) {
			*error = "ActInt dialog panel or qMenu is not ready";
		}
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	}
	// A fresh location entry parks the dialog panels in the hidden/no-redraw
	// state. A real conversation must make them live again.
	aciShowDialogOverlay();
	dialog_actint_mode_ = true;
	active_ = true;
	return true;
}

void LayoutUiRenderer::QuantDialogActInt() {
	if (!dialog_actint_mode_ || vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	if (vangers::legacy::act_int_dispatcher()->qMenu == nullptr || (vangers::legacy::act_int_dispatcher()->qMenu->flags & FMC_DATA_INIT) == 0 ||
		vangers::legacy::act_int_dispatcher()->qMenu->items == nullptr || vangers::legacy::act_int_dispatcher()->qMenu->items->Size == 0) {
		Stop();
		// An empty qMenu/panel set is a parked dialog, not an active one.
		// Clear the native panels so their empty background bars disappear.
		aciResetDialogOverlay();
	}
}

bool LayoutUiRenderer::StartWorldMessage(std::string *error) {
	Stop();
	script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (session == nullptr || vangers::legacy::act_int_dispatcher() == nullptr) {
		if (error != nullptr) {
			*error = "live scripting or ActInt is not running";
		}
		return false;
	}
	engine_ = &session->Engine();
	const char *language = lang() == RUSSIAN ? "ru" : "en";
	std::string language_error;
	script::SelectUiLanguage(*engine_, language, &language_error);
	LoadDynamicLabels();
	if (!script::StartUiScreen(*engine_, "world_message", &screen_, error)) {
		engine_ = nullptr;
		return false;
	}
	if (vangers::legacy::act_int_dispatcher()->curPrompt == nullptr || vangers::legacy::act_int_dispatcher()->curPrompt->NumStr == 0) {
		if (error != nullptr) {
			*error = "ActInt world prompt is not visible";
		}
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	}
	world_message_mode_ = true;
	active_ = true;
	return true;
}

void LayoutUiRenderer::QuantWorldMessage() {
	if (!world_message_mode_ || vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	if (vangers::legacy::act_int_dispatcher()->curPrompt == nullptr || vangers::legacy::act_int_dispatcher()->curPrompt->NumStr == 0) {
		Stop();
	}
}

bool LayoutUiRenderer::ValidateHudMenus(std::string *error) {
	const auto fail = [error](std::string message) {
		if (error != nullptr) {
			*error = std::move(message);
		}
		return false;
	};
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.kind != "actint_menu") {
			continue;
		}
		const std::string menu_name = "ActInt menu " + std::to_string(widget.menu_type);
		fncMenu *menu = FindActIntMenu(widget.menu_type);
		if (menu == nullptr) {
			return fail(menu_name + " is not available");
		}
		// The layout is authored in the 800x600 iscreen space. The native
		// menus are anchored to the real render surface, which can be larger
		// in desktop-resolution mode, so derive the expected screen position
		// from the native anchor instead of comparing raw coordinates.
		int expected_x = widget.x;
		int expected_y = widget.y;
		if ((menu->anchor & WIDGET_ANCHOR_RIGHT) != 0) {
			expected_x = XGR_MAXX - (I_RES_X - widget.x - widget.w) - widget.w;
		}
		if ((menu->anchor & WIDGET_ANCHOR_BOTTOM) != 0) {
			expected_y = XGR_MAXY - (I_RES_Y - widget.y - widget.h) - widget.h;
		}
		if (menu->PosX != expected_x || menu->PosY != expected_y || menu->SizeX != widget.w ||
			menu->SizeY != widget.h) {
			return fail(menu_name + " geometry differs from the layout");
		}
		if (widget.menu_visible_items > 0 && menu->VItems != widget.menu_visible_items) {
			return fail(menu_name + " visible-item count differs from the layout");
		}
		if (((menu->flags & FM_RANGE_FONT) != 0) != widget.menu_range_font) {
			return fail(menu_name + " font mode differs from the layout");
		}
		if (!widget.menu_bitmap.empty() &&
			(menu->bml_name == nullptr || widget.menu_bitmap != menu->bml_name)) {
			return fail(menu_name + " bitmap chrome differs from the layout");
		}
		if (!widget.menu_ibs.empty() &&
			(menu->ibs_name == nullptr || widget.menu_ibs != menu->ibs_name)) {
			return fail(menu_name + " IBS chrome differs from the layout");
		}
		for (const script::UiWidgetMenuRow &row : widget.rows) {
			// The shipped compiled resource can omit a source row for a game
			// mode or predate a source change (the .uib is generated). Validate
			// the label of every row the live menu exposes; presence itself is
			// owned by the ActInt game state.
			bool checked = false;
			bool matched = row.label.empty();
			fncMenuItem *item =
				menu->items != nullptr ? static_cast<fncMenuItem *>(menu->items->last) : nullptr;
			while (item != nullptr) {
				if (item->fnc_code == row.function_code) {
					checked = true;
					if (item->name != nullptr && row.label == item->name) {
						matched = true;
					}
				}
				item = static_cast<fncMenuItem *>(item->prev);
			}
			if (checked && !matched) {
				return fail(menu_name + " " + row.text + " label differs from the layout");
			}
		}
	}
	return true;
}

bool LayoutUiRenderer::StartHud(std::string *error) {
	Stop();
	script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (session == nullptr || vangers::legacy::act_int_dispatcher() == nullptr) {
		if (error != nullptr) {
			*error = "live scripting or ActInt is not running";
		}
		return false;
	}
	engine_ = &session->Engine();
	const char *language = lang() == RUSSIAN ? "ru" : "en";
	std::string language_error;
	script::SelectUiLanguage(*engine_, language, &language_error);
	LoadDynamicLabels();
	if (!script::StartUiScreen(*engine_, "hud", &screen_, error)) {
		engine_ = nullptr;
		return false;
	}
	if (vangers::legacy::act_int_dispatcher()->curMode != AS_INFO_MODE || (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) != 0) {
		if (error != nullptr) {
			*error = "ActInt HUD mode is not active";
		}
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	}
	if (!ValidateHudMenus(error)) {
		engine_ = nullptr;
		screen_ = script::UiScreenModel{};
		return false;
	}
	hud_mode_ = true;
	active_ = true;
	return true;
}

void LayoutUiRenderer::QuantHud() {
	if (!hud_mode_ || vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	if (vangers::legacy::act_int_dispatcher()->curMode != AS_INFO_MODE || (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) != 0) {
		Stop();
	}
}

std::string LayoutUiRenderer::HudMenusForTest() const {
	std::ostringstream out;
	out << "menu_draw=layout\n";
	int index = 0;
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.kind != "actint_menu") {
			continue;
		}
		out << "layout_menu=" << index << ",type=" << widget.menu_type << ",x=" << widget.x
			<< ",y=" << widget.y << ",sx=" << widget.w << ",sy=" << widget.h
			<< ",vitems=" << widget.menu_visible_items
			<< ",range_font=" << (widget.menu_range_font ? 1 : 0) << ",rows=" << widget.rows.size()
			<< '\n';
		for (std::size_t row = 0; row < widget.rows.size(); ++row) {
			const script::UiWidgetMenuRow &entry = widget.rows[row];
			out << "layout_menu_row=" << index << "," << row << ",fnc=" << entry.function_code
				<< ",text=" << entry.label << '\n';
		}
		index++;
	}
	return out.str();
}

bool LayoutUiRenderer::QuantPause(std::string *command) {
	if (!pause_mode_ || pause_screen_ == nullptr) {
		return false;
	}
	PollPauseInput();
	if (!pause_command_.empty()) {
		if (command != nullptr) {
			*command = pause_command_;
		}
		pause_command_.clear();
		return true;
	}
	DrawPause();
	return false;
}

void LayoutUiRenderer::DrawPause() {
	if (pause_screen_ == nullptr) {
		return;
	}
	// The layout owns the draw order. The background and each ACS object keep
	// their original native drawing primitive; drawing every frame also keeps
	// toggle/scroller changes immediate.
	if (pause_screen_->backRes != nullptr) {
		pause_screen_->backRes->redraw(-1, -1, 0, XGR_HIDDEN_FON);
	}
	if (pause_capture_pending_) {
		// Build resources capture the freshly drawn background the first time,
		// exactly like aciScreen::redraw's first-redraw pass.
		for (auto *resource = static_cast<aciScreenResource *>(pause_screen_->resources->fPtr);
			resource != nullptr;
			resource = static_cast<aciScreenResource *>(resource->next)) {
			if ((resource->flags & ACS_BUILD_RESOURCE) != 0) {
				resource->free();
				resource->load();
			}
		}
		pause_capture_pending_ = false;
	}
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (!IsAcsWidget(widget)) {
			continue;
		}
		const auto object = pause_objects_.find(widget.id);
		if (object != pause_objects_.end() && object->second != nullptr) {
			object->second->Quant();
			object->second->redraw();
		}
	}
	if (vangers::legacy::screen_dispatcher() != nullptr) {
		vangers::legacy::screen_dispatcher()->flush();
	}
}

void LayoutUiRenderer::PollPauseInput() {
	while (KeyBuf != nullptr && KeyBuf->size > 0) {
		SDL_Event *event = KeyBuf->get();
		if (event == nullptr) {
			break;
		}
		if (event->type == SDL_EVENT_KEY_DOWN && event->key.repeat == 0) {
			HandlePauseKey(static_cast<int>(event->key.scancode));
		}
	}
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}

	const int flags = vangers::legacy::act_int_dispatcher()->flags;
	const int x = vangers::legacy::mouse_x();
	const int y = vangers::legacy::mouse_y();

	if ((flags & aMS_MOVED) != 0) {
		vangers::legacy::act_int_dispatcher()->flags &= ~aMS_MOVED;
		if (pause_active_scroller_ != 0 && (vangers::legacy::mouse_l_flag() != 0 || vangers::legacy::mouse_r_flag() != 0)) {
			for (const script::UiWidgetModel &widget : screen_.widgets) {
				if (widget.acs_id == pause_active_scroller_) {
					ActivatePauseScroller(widget, x);
					break;
				}
			}
		}
	}
	if (vangers::legacy::mouse_l_flag() == 0 && vangers::legacy::mouse_r_flag() == 0) {
		pause_active_scroller_ = 0;
	}
	if ((flags & aMS_LEFT_PRESS) != 0) {
		vangers::legacy::act_int_dispatcher()->flags &= ~aMS_LEFT_PRESS;
		HandlePauseClick(x, y);
	}
	if ((flags & aMS_RIGHT_PRESS) != 0) {
		vangers::legacy::act_int_dispatcher()->flags &= ~aMS_RIGHT_PRESS;
		HandlePauseClick(x, y);
	}
}

void LayoutUiRenderer::HandlePauseKey(int scancode) {
	switch (scancode) {
	case SDL_SCANCODE_ESCAPE:
	case SDL_SCANCODE_R:
		ActivateAction("pause_resume", script::UiActionPayload{}, false);
		break;
	case SDL_SCANCODE_A:
		ActivateAction("pause_abort", script::UiActionPayload{}, false);
		break;
	case SDL_SCANCODE_S:
		// The original pause screen binds S on all four toggles.
		ActivateAction("pause_sound_mode", script::UiActionPayload{}, false);
		ActivateAction("pause_music_mode", script::UiActionPayload{}, false);
		ActivateAction("pause_tutorial_mode", script::UiActionPayload{}, false);
		ActivateAction("pause_autorun_mode", script::UiActionPayload{}, false);
		break;
	default:
		break;
	}
}

bool LayoutUiRenderer::HandlePauseClick(int x, int y) {
	for (auto widget = screen_.widgets.rbegin(); widget != screen_.widgets.rend(); ++widget) {
		if (!IsAcsWidget(*widget)) {
			continue;
		}
		const auto object = pause_objects_.find(widget->id);
		if (object == pause_objects_.end() || object->second == nullptr) {
			continue;
		}
		if (!object->second->CheckXY(x, y)) {
			continue;
		}
		if (widget->action.empty()) {
			return false;
		}
		if (object->second->type == ACS_SCROLLER_OBJ) {
			ActivatePauseScroller(*widget, x);
			pause_active_scroller_ = widget->acs_id;
		} else {
			ActivateAction(widget->action, script::UiActionPayload{}, false);
		}
		return true;
	}
	return false;
}

void LayoutUiRenderer::ActivatePauseScroller(const script::UiWidgetModel &widget, int x) {
	const auto object = pause_objects_.find(widget.id);
	if (object == pause_objects_.end() || object->second == nullptr) {
		return;
	}
	auto *scroller = static_cast<aciScreenScroller *>(object->second);
	scroller->Change(x);
	script::UiActionPayload payload;
	payload.has_value = true;
	payload.value = scroller->CurValue;
	ActivateAction(widget.action, payload, false);
}

bool LayoutUiRenderer::QuantSave(std::string *command) {
	if (!save_mode_ || save_screen_ == nullptr) {
		return false;
	}
	// The legacy dispatcher blinks the active input caret every three ticks.
	// The layout path does not run aciScreenDispatcher::Quant, so reproduce
	// that small piece of state here.
	if (vangers::legacy::screen_dispatcher() != nullptr && vangers::legacy::screen_dispatcher()->activeInput != nullptr) {
		++save_caret_timer_;
		if (save_caret_timer_ >= 3) {
			save_caret_timer_ = 0;
			char *text = vangers::legacy::screen_dispatcher()->activeInput->string;
			const std::size_t length = text != nullptr ? std::strlen(text) : 0;
			if (length > 0) {
				char &last = text[length - 1];
				last = last == '_' ? ' ' : '_';
				vangers::legacy::screen_dispatcher()->activeInput->flags |= ACS_REDRAW_OBJECT;
			}
		}
	} else {
		save_caret_timer_ = 0;
	}
	PollSaveInput();
	if (!save_command_.empty()) {
		if (command != nullptr) {
			*command = save_command_;
		}
		save_command_.clear();
		return true;
	}
	DrawSave();
	return false;
}

void LayoutUiRenderer::DrawSave() {
	if (save_screen_ == nullptr) {
		return;
	}
	if (save_screen_->backRes != nullptr) {
		save_screen_->backRes->redraw(-1, -1, 0, XGR_HIDDEN_FON);
	}
	if (save_capture_pending_) {
		for (auto *resource = static_cast<aciScreenResource *>(save_screen_->resources->fPtr);
			resource != nullptr;
			resource = static_cast<aciScreenResource *>(resource->next)) {
			if ((resource->flags & ACS_BUILD_RESOURCE) != 0) {
				resource->free();
				resource->load();
			}
		}
		save_capture_pending_ = false;
	}
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (!IsAcsWidget(widget)) {
			continue;
		}
		const auto object = save_objects_.find(widget.id);
		if (object != save_objects_.end() && object->second != nullptr) {
			object->second->Quant();
			object->second->redraw();
		}
	}
	if (vangers::legacy::screen_dispatcher() != nullptr) {
		vangers::legacy::screen_dispatcher()->flush();
	}
}

void LayoutUiRenderer::PollSaveInput() {
	while (KeyBuf != nullptr && KeyBuf->size > 0) {
		SDL_Event *event = KeyBuf->get();
		if (event == nullptr) {
			break;
		}
		if (event->type == SDL_EVENT_KEY_DOWN) {
			if (vangers::legacy::screen_dispatcher() != nullptr && vangers::legacy::screen_dispatcher()->activeInput != nullptr) {
				vangers::legacy::screen_dispatcher()->InputQuant(event);
			}
			if (event->key.repeat == 0) {
				HandleSaveKey(static_cast<int>(event->key.scancode));
			}
		} else if (event->type == SDL_EVENT_TEXT_INPUT) {
			if (vangers::legacy::screen_dispatcher() != nullptr && vangers::legacy::screen_dispatcher()->activeInput != nullptr) {
				vangers::legacy::screen_dispatcher()->InputQuant(event);
			}
		}
	}
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}

	const int flags = vangers::legacy::act_int_dispatcher()->flags;
	const int x = vangers::legacy::mouse_x();
	const int y = vangers::legacy::mouse_y();
	if ((flags & aMS_LEFT_PRESS) != 0) {
		vangers::legacy::act_int_dispatcher()->flags &= ~aMS_LEFT_PRESS;
		HandleSaveClick(x, y);
	}
	if ((flags & aMS_RIGHT_PRESS) != 0) {
		vangers::legacy::act_int_dispatcher()->flags &= ~aMS_RIGHT_PRESS;
		HandleSaveClick(x, y);
	}
}

void LayoutUiRenderer::HandleSaveKey(int scancode) {
	switch (scancode) {
	case SDL_SCANCODE_RETURN:
	case SDL_SCANCODE_KP_ENTER:
		ActivateAction("save_ok", script::UiActionPayload{}, false);
		break;
	case SDL_SCANCODE_ESCAPE:
		ActivateAction("save_cancel", script::UiActionPayload{}, false);
		break;
	default:
		break;
	}
}

bool LayoutUiRenderer::HandleSaveClick(int x, int y) {
	for (auto widget = screen_.widgets.rbegin(); widget != screen_.widgets.rend(); ++widget) {
		if (!IsAcsWidget(*widget)) {
			continue;
		}
		const auto object = save_objects_.find(widget->id);
		if (object == save_objects_.end() || object->second == nullptr) {
			continue;
		}
		if (!object->second->CheckXY(x, y)) {
			continue;
		}
		if (widget->acs_slot >= 0) {
			script::UiActionPayload payload;
			payload.has_slot = true;
			payload.slot = widget->acs_slot;
			const std::string action = widget->action.empty() ? "save_slot" : widget->action;
			ActivateAction(action, payload, false);
		} else if (!widget->action.empty()) {
			ActivateAction(widget->action, script::UiActionPayload{}, false);
		}
		return true;
	}
	return false;
}

void LayoutUiRenderer::BeginSaveSlot(int slot) {
	if (!save_mode_ || vangers::legacy::screen_dispatcher() == nullptr || slot < 0 || slot >= ACS_NUM_SLOTS) {
		return;
	}
	const auto found = save_slots_.find(slot);
	if (found == save_slots_.end() || found->second == nullptr) {
		return;
	}
	// The native helper cancels the previous edit and restores its backup,
	// exactly like the original PrepareInput-on-click path.
	acsPrepareSlotNameInput(found->second->ID, slot);
	vangers::legacy::screen_dispatcher()->PrepareInput(found->second->ID);
}

void LayoutUiRenderer::SaveKeyForTest(int scancode) {
	if (save_mode_) {
		HandleSaveKey(scancode);
	}
}

void LayoutUiRenderer::SaveClickForTest(int x, int y) {
	if (save_mode_) {
		HandleSaveClick(x, y);
	}
}

void LayoutUiRenderer::SaveActivateForTest(std::string_view action) {
	if (!save_mode_) {
		return;
	}
	ActivateAction(action, script::UiActionPayload{}, false);
}

void LayoutUiRenderer::SaveTextForTest(std::string_view text) {
	if (!save_mode_ || vangers::legacy::screen_dispatcher() == nullptr || vangers::legacy::screen_dispatcher()->activeInput == nullptr) {
		return;
	}
	// SDL text events carry one glyph each; feed the same shape so the native
	// input helper appends every character instead of only the first one.
	std::size_t index = 0;
	while (index < text.size()) {
		const unsigned char lead = static_cast<unsigned char>(text[index]);
		std::size_t length = 1;
		if ((lead & 0xE0) == 0xC0) {
			length = 2;
		} else if ((lead & 0xF0) == 0xE0) {
			length = 3;
		} else if ((lead & 0xF8) == 0xF0) {
			length = 4;
		}
		if (index + length > text.size()) {
			length = 1;
		}
		const std::string glyph(text.substr(index, length));
		index += length;
		SDL_Event event{};
		event.type = SDL_EVENT_TEXT_INPUT;
		event.text.text = glyph.c_str();
		vangers::legacy::screen_dispatcher()->InputQuant(&event);
	}
}

void LayoutUiRenderer::QuantEscave() {
	if (!EscaveActive()) {
		return;
	}
	if (vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr != escave_screen_) {
		// The shop is another iscreen; hand pixels and input back to it until
		// its back button returns to the location screen.
		Stop();
		return;
	}
	if (XGR_MouseObj.PosZ != last_wheel_) {
		const int delta = XGR_MouseObj.PosZ - last_wheel_;
		last_wheel_ = XGR_MouseObj.PosZ;
		if (screen_.name == "server_select_game" && !game_mode_rows_.empty()) {
			ChangeGameModePage(delta > 0 ? -1 : 1);
		}
	}
	Render();
}

bool LayoutUiRenderer::HandleLiveInput(int code, int x, int y) {
	if (!EscaveActive() || vangers::legacy::iscreen_dispatcher() == nullptr) {
		return false;
	}
	const bool unified_select =
		screen_.name == "server_select_game" && !game_mode_rows_.empty();
	if (unified_select && !game_mode_press_id_.empty()) {
		// The legacy selection event ignores input while its press animation
		// runs; the unified rows keep the same rule for both base and mod rows.
		return true;
	}
	if (code != -1 && code != -2) {
		if (code == -3) {
			// Mouse motion: unified mode rows focus from the same state that
			// keyboard navigation uses. Consume the legacy -3 hover event for
			// those rows so the native base objects cannot select a different
			// row behind the layout focus.
			if (screen_.name == "server_select_game" && !game_mode_rows_.empty()) {
				const script::UiWidgetModel *hit = HitTest(x, y);
				if (hit != nullptr &&
					(hit->action.rfind("select_mode:", 0) == 0 ||
					 IsBaseGameModeAction(hit->action))) {
					FocusGameModeItem(hit->id);
					return true;
				}
			}
			return false;
		}
		if (screen_.name == "server_select_game" && !game_mode_rows_.empty()) {
			if (code == SDL_SCANCODE_UP) {
				FocusGameMode(-1);
				return true;
			}
			if (code == SDL_SCANCODE_DOWN) {
				FocusGameMode(1);
				return true;
			}
			if (code == SDL_SCANCODE_PAGEUP) {
				ChangeGameModePage(-1);
				return true;
			}
			if (code == SDL_SCANCODE_PAGEDOWN) {
				ChangeGameModePage(1);
				return true;
			}
			if (code == SDL_SCANCODE_RETURN || code == SDL_SCANCODE_KP_ENTER ||
				code == SDL_SCANCODE_SPACE) {
				constexpr std::string_view prefix = "mod_mode_";
				if (game_mode_focus_.rfind(prefix, 0) == 0) {
					BeginGameModePress(
						"select_mode:" +
						game_mode_focus_.substr(std::strlen("mod_mode_"))
					);
					return true;
				}
				if (IsBaseGameModeAction(game_mode_focus_)) {
					BeginGameModePress(game_mode_focus_);
					return true;
				}
				return false;
			}
		}
		// Movement must still reach the legacy prompt handler; keyboard
		// shortcuts keep driving the original button events.
		return false;
	}
	const script::UiWidgetModel *hit = HitTest(x, y);
	if (hit == nullptr || (hit->kind != "image" && hit->kind != "hitbox")) {
		// Matrix/item interactions and empty space stay with ActInt.
		return false;
	}
	switch (code) {
	case -1: // iMOUSE_LEFT_PRESS_CODE
		HandleClick(x, y);
		return true;
	case -2: // iMOUSE_RIGHT_PRESS_CODE
		HandleRightClick(x, y);
		return true;
	default:
		return false;
	}
}

void LayoutUiRenderer::Stop() {
	active_ = false;
	engine_ = nullptr;
	screen_ = script::UiScreenModel{};
	focus_order_.clear();
	focused_.clear();
	list_index_ = 0;
	status_.clear();
	pending_command_.clear();
	load_slot_ = -1;
	last_wheel_ = 0;
	empty_slot_label_ = "Empty slot";
	unnamed_save_label_ = "Unnamed save";
	on_label_ = "ON";
	off_label_ = "OFF";
	controls_on_label_ = "ON";
	controls_off_label_ = "OFF";
	capturing_ = false;
	capture_id_.clear();
	capture_control_ = 0;
	capture_slot_ = 0;
	capture_frame_ = 0;
	button_scales_.clear();
	button_smooth_.clear();
	press_smooth_ = false;
	press_rise_frames_ = 0;
	press_smooth_frames_ = 0;
	press_hold_frames_ = 0;
	press_hold_started_ = false;
	press_id_.clear();
	press_action_.clear();
	sliders_.clear();
	legacy_widgets_.clear();
	background_heights_.clear();
	background_colors_.clear();
	has_background_ = false;
	escave_mode_ = false;
	escave_shop_page_ = false;
	escave_draw_globals_ = false;
	native_page_ = false;
	escave_screen_ = nullptr;
	escave_offset_ = 0;
	results_mode_ = false;
	results_screen_ = nullptr;
	results_offset_ = 0;
	save_mode_ = false;
	game_mode_rows_.clear();
	game_mode_page_ = 0;
	game_mode_focus_.clear();
	game_mode_scales_.clear();
	game_mode_press_id_.clear();
	game_mode_press_action_.clear();
	game_mode_press_frames_ = 0;
	game_mode_press_ready_ = false;
	if (save_screen_ != nullptr) {
		if (vangers::legacy::screen_dispatcher() != nullptr && vangers::legacy::screen_dispatcher()->activeInput != nullptr &&
			vangers::legacy::screen_dispatcher()->curScr == save_screen_) {
			vangers::legacy::screen_dispatcher()->CancelInput();
		}
		if (vangers::legacy::screen_dispatcher() != nullptr && vangers::legacy::screen_dispatcher()->curScr == save_screen_) {
			vangers::legacy::screen_dispatcher()->curScr = save_previous_screen_;
		}
		FreeAcsScreen(save_screen_);
	}
	save_screen_ = nullptr;
	save_previous_screen_ = nullptr;
	save_capture_pending_ = false;
	save_objects_.clear();
	save_slots_.clear();
	save_command_.clear();
	save_caret_timer_ = 0;
	pause_mode_ = false;
	if (pause_screen_ != nullptr) {
		if (vangers::legacy::screen_dispatcher() != nullptr && vangers::legacy::screen_dispatcher()->curScr == pause_screen_) {
			vangers::legacy::screen_dispatcher()->curScr = pause_previous_screen_;
		}
		FreeAcsScreen(pause_screen_);
	}
	pause_screen_ = nullptr;
	pause_previous_screen_ = nullptr;
	pause_capture_pending_ = false;
	pause_objects_.clear();
	pause_active_scroller_ = 0;
	pause_command_.clear();
	inventory_mode_ = false;
	shop_actint_mode_ = false;
	dialog_actint_mode_ = false;
	world_message_mode_ = false;
	hud_mode_ = false;
}

bool LayoutUiRenderer::LoadScreen(std::string_view name, std::string *error) {
	if (engine_ == nullptr) {
		if (error != nullptr) {
			*error = "UI renderer has no script engine";
		}
		return false;
	}
	script::UiScreenModel screen;
	const bool loaded = name == "main_menu" ? script::StartUiScreen(*engine_, name, &screen, error)
											: script::LoadUiScreen(*engine_, name, &screen, error);
	if (!loaded) {
		return false;
	}
	screen_ = std::move(screen);
	MergeMenuDecorations();
	// Lua catalogs are UTF-8; iscreen fonts and iStrLen work with the legacy
	// single-byte CP866 encoding. Convert catalog labels once per screen load;
	// slot names added below already come from CP866 save files.
	for (script::UiWidgetModel &widget : screen_.widgets) {
		if (!widget.label.empty()) {
			widget.label = settings::utf8_to_cp866(widget.label);
		}
		if (!widget.alt_label.empty()) {
			widget.alt_label = settings::utf8_to_cp866(widget.alt_label);
		}
		// fncMenu row names are compared with the CP866 names stored in the
		// native ActInt menu, so convert the resolved catalog labels once here.
		for (script::UiWidgetMenuRow &row : widget.rows) {
			if (!row.label.empty()) {
				row.label = settings::utf8_to_cp866(row.label);
			}
		}
	}
	list_index_ = 0;
	status_.clear();
	capturing_ = false;
	capture_id_.clear();
	capture_control_ = 0;
	capture_slot_ = 0;
	capture_frame_ = 0;
	if (screen_.name == "load_menu") {
		RefreshSlots();
	} else {
		slots_ = {};
	}
	RefreshKeyLabels();
	DecorateLabels();
	RebuildFocus();
	LoadSliders();
	BuildLegacyWidgets();
	button_scales_.clear();
	button_smooth_.clear();
	press_smooth_ = false;
	press_rise_frames_ = 0;
	press_smooth_frames_ = 0;
	press_hold_frames_ = 0;
	press_hold_started_ = false;
	press_id_.clear();
	press_action_.clear();
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		// Only legacy selectable objects rest engraved; non-selectable toggles
		// (graphics/sound) always render at full height.
		if (widget.kind == "button" && widget.focusable) {
			button_scales_[widget.id] = widget.id == focused_ ? 256 : -255;
			button_smooth_[widget.id] = 0;
		}
	}
	return true;
}

void LayoutUiRenderer::RebuildFocus() {
	focus_order_.clear();
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (!widget.visible) {
			continue;
		}
		// focusable is resolved by the layout model (explicit flag or the
		// button/list/input default), so an explicit false stays false.
		if (widget.focusable) {
			focus_order_.push_back(widget.id);
		}
	}
	std::sort(
		focus_order_.begin(),
		focus_order_.end(),
		[this](const std::string &left, const std::string &right) {
			const script::UiWidgetModel *a = screen_.Find(left);
			const script::UiWidgetModel *b = screen_.Find(right);
			if (a == nullptr || b == nullptr) {
				return left < right;
			}
			if (a->y != b->y) {
				return a->y < b->y;
			}
			if (a->x != b->x) {
				return a->x < b->x;
			}
			return a->id < b->id;
		}
	);
	if (focus_order_.empty()) {
		focused_.clear();
		return;
	}
	if (std::find(focus_order_.begin(), focus_order_.end(), focused_) == focus_order_.end()) {
		focused_ = focus_order_.front();
	}
}

void LayoutUiRenderer::FocusNext(int delta) {
	if (focus_order_.empty()) {
		return;
	}
	auto current = std::find(focus_order_.begin(), focus_order_.end(), focused_);
	int index = current == focus_order_.end()
					? 0
					: static_cast<int>(std::distance(focus_order_.begin(), current));
	const int count = static_cast<int>(focus_order_.size());
	index = ((index + delta) % count + count) % count;
	SetFocus(focus_order_[static_cast<std::size_t>(index)]);
}

void LayoutUiRenderer::SetFocus(std::string id) {
	if (focused_ == id) {
		return;
	}
	focused_ = std::move(id);
	PlaySelectSound();
}

void LayoutUiRenderer::AdvanceAnimations() {
	// Global menu decorations (bugs/logos) still use the legacy event system.
	// Advance their active event here; Render redraws the objects afterwards.
	if (vangers::legacy::iscreen_dispatcher() != nullptr && vangers::legacy::iscreen_dispatcher()->curScr != nullptr) {
		vangers::legacy::iscreen_dispatcher()->EventQuant();
	}
	// The legacy menu changes height scale over CHANGE_OBJ_TIME (~7 frames).
	// Selectable text rests at I_UNSELECT_SCALE (-255) and rises to 256.
	constexpr int kStep = 73;
	constexpr int kMoveToScreenTime = 10;
	std::string pending_action;
	for (auto &entry : button_scales_) {
		if (!press_id_.empty() && entry.first == press_id_) {
			// A right click on a non-selected row first rises it over
			// PRESS_OBJ_TIME (seven frames), exactly like rise_obj. Only then
			// start smooth_obj 4 and the eight-frame hide_obj.
			if (press_rise_frames_ > 0) {
				if (entry.second < 256) {
					entry.second = std::min(256, entry.second + kStep);
				}
				--press_rise_frames_;
				continue;
			}
			if (press_smooth_frames_ > 0) {
				--press_smooth_frames_;
				auto smooth = button_smooth_.find(entry.first);
				if (smooth != button_smooth_.end() && smooth->second < 4) {
					++smooth->second;
				}
				continue;
			}
			// The legacy event still spends MOVE2SCREEN_TIME frames after
			// hide_obj/lower_obj. Keep the finished state on screen for that
			// time so the row is actually seen fully dissolved/pressed before
			// the layout switches screens.
			if (press_hold_frames_ > 0) {
				--press_hold_frames_;
				continue;
			}
			if (press_hold_started_) {
				continue;
			}
			if (entry.second > press_target_) {
				entry.second = std::max(press_target_, entry.second - press_step_);
			} else if (entry.second < press_target_) {
				entry.second = std::min(press_target_, entry.second + press_step_);
			}
			if (entry.second == press_target_) {
				press_hold_frames_ = kMoveToScreenTime;
				press_hold_started_ = true;
			}
			continue;
		}
		const int target = entry.first == focused_ ? 256 : -255;
		if (entry.second < target) {
			entry.second = std::min(target, entry.second + kStep);
		} else if (entry.second > target) {
			entry.second = std::max(target, entry.second - kStep);
		}
	}
	if (!press_id_.empty()) {
		const auto pressed = button_scales_.find(press_id_);
		if (press_hold_frames_ == 0 &&
			(pressed == button_scales_.end() || pressed->second == press_target_)) {
			if (pending_action.empty()) {
				pending_action = press_action_;
			}
			const auto smooth = button_smooth_.find(press_id_);
			if (smooth != button_smooth_.end()) {
				smooth->second = 0;
			}
			// The legacy right-click event rises the row again before the
			// screen change; keep it visible if the action cannot switch.
			if (press_smooth_ && pressed != button_scales_.end()) {
				pressed->second = 256;
			}
			press_smooth_ = false;
			press_rise_frames_ = 0;
			press_smooth_frames_ = 0;
			press_hold_frames_ = 0;
			press_hold_started_ = false;
			press_id_.clear();
			press_action_.clear();
		}
	}
	// Credit logos run the original scale_obj/smooth_obj/rise_obj sequence:
	// seven frames down to -200 and seven back to 256, then the page opens.
	// A right click only pulses SmoothLevel 3 -> 0 like the legacy event.
	for (auto &state : legacy_widgets_) {
		iScreenObject *object = state->object.get();
		if (object == nullptr) {
			continue;
		}
		switch (state->phase) {
		case 1:
			object->ScaleQuant();
			object->SmoothQuant();
			if (--state->frames <= 0) {
				object->HeightScaleDelta = (256 - object->curHeightScale) / 7;
				StartLegacySmooth(object, 0, 7);
				state->phase = 2;
				state->frames = 7;
			}
			break;
		case 2:
			object->ScaleQuant();
			object->SmoothQuant();
			if (--state->frames <= 0) {
				state->phase = 0;
				if (pending_action.empty()) {
					pending_action = state->action;
				}
			}
			break;
		case 3:
			object->SmoothQuant();
			if (--state->frames <= 0) {
				StartLegacySmooth(object, 0, 5);
				state->phase = 4;
				state->frames = 5;
			}
			break;
		case 4:
			object->SmoothQuant();
			if (--state->frames <= 0) {
				state->phase = 0;
			}
			break;
		default:
			break;
		}
	}
	if (!pending_action.empty()) {
		ActivateAction(pending_action, script::UiActionPayload{});
	}
}

const script::UiWidgetModel *LayoutUiRenderer::FocusedWidget() const {
	return screen_.Find(focused_);
}

const script::UiWidgetModel *LayoutUiRenderer::HitTest(int x, int y) const {
	if (escave_mode_) {
		// The shop is the 800-offset iscreen; layout widgets keep absolute
		// canvas coordinates while mouse input arrives in 0..799 screen space.
		x += escave_offset_;
	}
	const script::UiWidgetModel *hit = nullptr;
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (!widget.visible || !IsInteractiveWidget(widget)) {
			continue;
		}
		int left = widget.x;
		int top = widget.y;
		int width = widget.w;
		int height = widget.h;
		TextWidgetRect(widget, &left, &top, &width, &height);
		if (x >= left && y >= top && x < left + width && y < top + height) {
			hit = &widget;
		}
	}
	return hit;
}

void LayoutUiRenderer::PollInput() {
	while (KeyBuf != nullptr && KeyBuf->size > 0) {
		SDL_Event *event = KeyBuf->get();
		if (event == nullptr) {
			break;
		}
		if (event->type == SDL_EVENT_KEY_DOWN) {
			if (event->key.repeat != 0) {
				continue;
			}
			HandleKey(static_cast<int>(event->key.scancode));
		} else if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && capturing_) {
			// The legacy input_string also accepted controller buttons; they
			// are stored with the same mask as controls.dat.
			AssignCapturedKey(static_cast<int>(event->gbutton.button) | SDLK_GAMEPAD_BUTTON_MASK);
		}
	}
	if (vangers::legacy::iscreen_dispatcher() == nullptr) {
		return;
	}
	if (vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		// A decorative global object is playing its legacy event; do not start
		// a layout action until it ends.
		vangers::legacy::iscreen_dispatcher()->flags &= ~(MS_LEFT_PRESS | MS_RIGHT_PRESS);
		return;
	}
	if ((vangers::legacy::iscreen_dispatcher()->flags & MS_MOVED) != 0) {
		vangers::legacy::iscreen_dispatcher()->flags &= ~MS_MOVED;
		Hover(XGR_MouseObj.PosX, XGR_MouseObj.PosY);
	}
	if ((vangers::legacy::iscreen_dispatcher()->flags & MS_LEFT_PRESS) != 0) {
		vangers::legacy::iscreen_dispatcher()->flags &= ~MS_LEFT_PRESS;
		if (!decorations_loaded_ && screen_.name == "main_menu" &&
			DecorativeObjectAt(vangers::legacy::iscreen_dispatcher(), XGR_MouseObj.PosX, XGR_MouseObj.PosY)) {
			vangers::legacy::screen_offs() = 0;
			vangers::legacy::mouse_x() = XGR_MouseObj.PosX;
			vangers::legacy::mouse_y() = XGR_MouseObj.PosY;
			vangers::legacy::iscreen_dispatcher()->CheckScanCode(-1);
			if (vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
				return;
			}
		}
		HandleClick(XGR_MouseObj.PosX, XGR_MouseObj.PosY);
	}
	if ((vangers::legacy::iscreen_dispatcher()->flags & MS_RIGHT_PRESS) != 0) {
		vangers::legacy::iscreen_dispatcher()->flags &= ~MS_RIGHT_PRESS;
		if (!decorations_loaded_ && screen_.name == "main_menu" &&
			DecorativeObjectAt(vangers::legacy::iscreen_dispatcher(), XGR_MouseObj.PosX, XGR_MouseObj.PosY)) {
			vangers::legacy::screen_offs() = 0;
			vangers::legacy::mouse_x() = XGR_MouseObj.PosX;
			vangers::legacy::mouse_y() = XGR_MouseObj.PosY;
			vangers::legacy::iscreen_dispatcher()->CheckScanCode(-2);
			if (vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
				return;
			}
		}
		HandleRightClick(XGR_MouseObj.PosX, XGR_MouseObj.PosY);
	}
	if (XGR_MouseObj.PosZ != last_wheel_) {
		const int delta = XGR_MouseObj.PosZ - last_wheel_;
		last_wheel_ = XGR_MouseObj.PosZ;
		const script::UiWidgetModel *widget = FocusedWidget();
		if (widget != nullptr && widget->kind == "list") {
			ChangeListSelection(delta > 0 ? -1 : 1);
		}
	}
}

void LayoutUiRenderer::HandleKey(int scancode) {
	// While a key-binding widget waits for input the legacy input_string
	// consumes the key events itself: Escape restores the old binding instead
	// of leaving the screen.
	if (capturing_) {
		if (scancode == SDL_SCANCODE_ESCAPE) {
			capturing_ = false;
			capture_id_.clear();
			capture_frame_ = 0;
			return;
		}
		AssignCapturedKey(scancode);
		return;
	}
	if (screen_.name == "intro") {
		// The original TextScreen binds Right/Tab/Return to Next, Left to Prev,
		// Space to Play and Escape to the main menu. Both mouse buttons run the
		// same bitmap-button animation.
		switch (scancode) {
		case SDL_SCANCODE_ESCAPE:
			ActivateAction("back", script::UiActionPayload{});
			break;
		case SDL_SCANCODE_RIGHT:
		case SDL_SCANCODE_TAB:
		case SDL_SCANCODE_RETURN:
		case SDL_SCANCODE_KP_ENTER:
			ActivateImage("next");
			break;
		case SDL_SCANCODE_LEFT:
			ActivateImage("prev");
			break;
		case SDL_SCANCODE_SPACE:
			ActivateImage("play");
			break;
		default:
			break;
		}
		return;
	}
	if (IsControlsMenu()) {
		// The legacy menu names the first row as default_obj; Return/Space open
		// the basic-controls page while Escape returns to Options.
		if (scancode == SDL_SCANCODE_RETURN || scancode == SDL_SCANCODE_KP_ENTER ||
			scancode == SDL_SCANCODE_SPACE) {
			ActivateAction("movement", script::UiActionPayload{});
		} else if (scancode == SDL_SCANCODE_ESCAPE) {
			ActivateAction("back", script::UiActionPayload{});
		}
		return;
	}
	if (IsControlsPage()) {
		// Back/Prior pages had Page Up for Back and Page Down for More.
		if (scancode == SDL_SCANCODE_ESCAPE || scancode == SDL_SCANCODE_PAGEUP) {
			ActivateAction("back", script::UiActionPayload{});
		} else if (scancode == SDL_SCANCODE_PAGEDOWN) {
			ActivateAction("more", script::UiActionPayload{});
		}
		return;
	}
	switch (scancode) {
	case SDL_SCANCODE_UP:
		if (const script::UiWidgetModel *widget = FocusedWidget();
			widget != nullptr && widget->kind == "list") {
			ChangeListSelection(-1);
		} else {
			FocusNext(-1);
		}
		break;
	case SDL_SCANCODE_DOWN:
		if (const script::UiWidgetModel *widget = FocusedWidget();
			widget != nullptr && widget->kind == "list") {
			ChangeListSelection(1);
		} else {
			FocusNext(1);
		}
		break;
	case SDL_SCANCODE_RETURN:
	case SDL_SCANCODE_KP_ENTER:
	case SDL_SCANCODE_SPACE: {
		const script::UiWidgetModel *widget = FocusedWidget();
		if (widget != nullptr) {
			ActivateWidget(*widget);
		}
		break;
	}
	case SDL_SCANCODE_ESCAPE:
		if (screen_.name == "main_menu") {
			UpdatePendingCommand("quit");
		} else {
			ActivateAction("back", script::UiActionPayload{});
		}
		break;
	default:
		break;
	}
}

void LayoutUiRenderer::Hover(int x, int y) {
	const int logical_x = LogicalX(x);
	const int logical_y = LogicalY(y);
	const script::UiWidgetModel *widget = HitTest(logical_x, logical_y);
	if (widget == nullptr) {
		return;
	}
	if (std::find(focus_order_.begin(), focus_order_.end(), widget->id) != focus_order_.end()) {
		SetFocus(widget->id);
	}
}

void LayoutUiRenderer::HandleRightClick(int x, int y) {
	// The legacy event dispatcher ignores new input until the active
	// press/smooth/hide event has finished.
	if (!press_id_.empty()) {
		return;
	}
	if (const script::UiWidgetModel *decoration = DecorationAt(x, y)) {
		// Global menu bugs answer either mouse button with the original
		// smooth pulse; they sit above the page rows like the native objects.
		StartLegacyAnimation(*decoration, screen_.name != "intro");
		return;
	}
	const int logical_x = LogicalX(x);
	const int logical_y = LogicalY(y);
	const script::UiWidgetModel *widget = HitTest(logical_x, logical_y);
	if (escave_mode_) {
		if (widget != nullptr && (widget->kind == "image" || widget->kind == "hitbox")) {
			const bool unified_mode =
				screen_.name == "server_select_game" && !game_mode_rows_.empty();
			const bool mod_row = widget->action.rfind("select_mode:", 0) == 0;
			const bool base_row = unified_mode && IsBaseGameModeAction(widget->action);
			if (mod_row || base_row) {
				// Right click also changes the shared keyboard/mouse focus;
				// it never opens the mod parameter page directly.
				if (widget->id != game_mode_focus_) {
					FocusGameModeItem(widget->id);
				}
				return;
			}
			if (widget->action.rfind("select_mode_page", 0) == 0) {
				ActivateAction(widget->action, script::UiActionPayload{}, false);
				return;
			}
			ActivateAction(widget->action, script::UiActionPayload{}, false);
			vangers::legacy::mouse_x() = logical_x;
			vangers::legacy::mouse_y() = logical_y;
			if (vangers::legacy::iscreen_dispatcher() != nullptr && vangers::legacy::iscreen_dispatcher()->curScr != nullptr &&
				vangers::legacy::iscreen_dispatcher()->ActiveEv == nullptr) {
				vangers::legacy::iscreen_dispatcher()->curScr->CheckScanCode(-2);
			}
		}
		// The original location screen has no empty-space back event.
		return;
	}
	if (widget != nullptr && widget->kind == "key") {
		// Right click clears the binding in the original iscreen.
		DeleteBinding(*widget);
		return;
	}
	if (widget != nullptr && widget->kind == "image") {
		// Credit logos answer a right click with the original smooth pulse;
		// intro bitmap buttons run their normal press event on either button.
		StartLegacyAnimation(*widget, screen_.name != "intro");
		return;
	}
	if (screen_.name == "intro") {
		return;
	}
	if (screen_.name.rfind("credits", 0) == 0) {
		// The legacy credits pages only react on their own Back/More labels.
		if (widget != nullptr && widget->kind == "button") {
			ActivateWidget(*widget);
		}
		return;
	}
	// The legacy non-selectable pages react to either mouse button: sound and
	// graphics triggers toggle and scrollers jump to the clicked step.
	if (widget != nullptr && (screen_.name == "sound" || screen_.name == "graphics")) {
		if (widget->kind == "slider") {
			ActivateSlider(*widget, logical_x);
		} else {
			ActivateWidget(*widget);
		}
		return;
	}
	if (IsControlsMenu() || IsControlsPage()) {
		// The original pages only react on their own objects.
		return;
	}
	if (widget != nullptr && widget->kind == "button" && !widget->action.empty() &&
		std::find(focus_order_.begin(), focus_order_.end(), widget->id) != focus_order_.end()) {
		// Legacy right click on a non-selected row rises it for seven frames,
		// then runs smooth_obj 4 and the eight-frame hide event.
		const bool already_focused = focused_ == widget->id;
		SetFocus(widget->id);
		BeginPress(*widget, 0, 32, true, already_focused);
		return;
	}
	if (screen_.name == "main_menu") {
		// The legacy Main Screen has no empty-space right-click event.
		return;
	}
	ActivateAction("back", script::UiActionPayload{});
}

void LayoutUiRenderer::HandleClick(int x, int y) {
	if (!press_id_.empty()) {
		return;
	}
	if (escave_mode_ && screen_.name == "server_select_game" && !game_mode_rows_.empty() &&
		!game_mode_press_id_.empty()) {
		return;
	}
	if (const script::UiWidgetModel *decoration = DecorationAt(x, y)) {
		// The native global Bug* objects consumed the click before the page
		// widgets; keep that priority and run the same scale/smooth pulse.
		StartLegacyAnimation(*decoration);
		return;
	}
	const int logical_x = LogicalX(x);
	const int logical_y = LogicalY(y);
	const script::UiWidgetModel *widget = HitTest(logical_x, logical_y);
	if (widget == nullptr) {
		return;
	}
	if (escave_mode_ && (widget->kind == "image" || widget->kind == "hitbox")) {
		if (widget->action.rfind("select_mode_page", 0) == 0) {
			ActivateAction(widget->action, script::UiActionPayload{}, false);
			return;
		}
		const bool unified_mode =
			screen_.name == "server_select_game" && !game_mode_rows_.empty();
		const bool mod_row = widget->action.rfind("select_mode:", 0) == 0;
		const bool base_row = unified_mode && IsBaseGameModeAction(widget->action);
		if (mod_row || base_row) {
			// Unified built-in/mod rows share the same selection semantics:
			// clicking an unfocused row focuses it; clicking the focused row
			// plays the same press-into-terrain animation before opening the
			// parameters page.
			if (widget->id != game_mode_focus_) {
				FocusGameModeItem(widget->id);
				return;
			}
			BeginGameModePress(widget->action);
			return;
		}
		// The layout validates the named action; the original iscreen object
		// keeps the actual event, scale/smooth animation and shop transition.
		ActivateAction(widget->action, script::UiActionPayload{}, false);
		vangers::legacy::mouse_x() = logical_x;
		vangers::legacy::mouse_y() = logical_y;
		if (vangers::legacy::iscreen_dispatcher() != nullptr && vangers::legacy::iscreen_dispatcher()->curScr != nullptr && vangers::legacy::iscreen_dispatcher()->ActiveEv == nullptr) {
			vangers::legacy::iscreen_dispatcher()->curScr->CheckScanCode(-1);
		}
		return;
	}
	const bool was_focused = focused_ == widget->id;
	if (std::find(focus_order_.begin(), focus_order_.end(), widget->id) != focus_order_.end()) {
		SetFocus(widget->id);
	}
	if (widget->kind == "key") {
		BeginKeyCapture(*widget);
		return;
	}
	if (widget->kind == "image") {
		StartLegacyAnimation(*widget);
		return;
	}
	if (widget->kind == "slider") {
		ActivateSlider(*widget, logical_x);
		return;
	}
	if (widget->kind == "list") {
		if (widget->h <= 0) {
			return;
		}
		const int row = (logical_y - widget->y) * 10 / widget->h;
		if (row >= 0 && row < static_cast<int>(slots_.size())) {
			list_index_ = row;
			if (widget->action == "select") {
				ActivateWidget(*widget);
			}
		}
		return;
	}
	if (widget->kind == "button" && !widget->action.empty() &&
		std::find(focus_order_.begin(), focus_order_.end(), widget->id) != focus_order_.end()) {
		// A left click on a resting row only selects it (EV_CHANGE_OBJ); the
		// second click on the selected row runs low_obj and the action.
		if (!was_focused) {
			return;
		}
		BeginPress(*widget, I_UNSELECT_SCALE, 73);
		return;
	}
	ActivateWidget(*widget);
}

void LayoutUiRenderer::ActivateWidget(const script::UiWidgetModel &widget) {
	if (widget.action.empty()) {
		return;
	}
	script::UiActionPayload payload;
	std::string action = widget.action;
	if (action.rfind("select_mode:", 0) == 0) {
		payload.has_name = true;
		payload.name = action.substr(std::strlen("select_mode:"));
		action = "select_mode";
	}
	if (action == "set_volume") {
		const bool music = widget.id == "music";
		const int maximum =
			std::max(1, iGetOptionValue(music ? iMUSIC_VOLUME_MAX : iSOUND_VOLUME_MAX));
		const int current = iGetOptionValue(music ? iMUSIC_VOLUME_CUR : iSOUND_VOLUME_CUR);
		const int step = std::max(1, maximum / 4);
		int next = current + step;
		if (next > maximum) {
			next = 0;
		}
		payload.has_channel = true;
		payload.channel = music ? "music" : "sound";
		payload.has_value = true;
		payload.value = std::min(maximum, std::max(0, next));
	} else if (action == "set_fullscreen") {
		payload.has_enabled = true;
		payload.enabled = iGetOptionValue(iFULLSCREEN) == 0;
	} else if (action == "select") {
		payload.has_slot = true;
		payload.slot = list_index_;
		payload.has_has_save = true;
		payload.has_save = slots_[static_cast<std::size_t>(list_index_)].present;
	}
	ActivateAction(action, payload);
}

void LayoutUiRenderer::ActivateSlider(const script::UiWidgetModel &widget, int x) {
	const auto slider = sliders_.find(widget.id);
	if (slider == sliders_.end()) {
		return;
	}
	const iScrollerElement &art = slider->second->art;
	const int step = std::max(1, static_cast<int>(art.bSizeX) + art.space);
	const int maximum = widget.max_value > 0 ? widget.max_value : art.maxValue;
	const int value = std::min(maximum, std::max(0, (x - widget.x) / step));
	script::UiActionPayload payload;
	payload.has_channel = true;
	payload.channel = widget.id == "music_volume" ? "music" : "sound";
	payload.has_value = true;
	payload.value = value;
	ActivateAction(widget.action, payload);
}

void LayoutUiRenderer::BeginKeyCapture(const script::UiWidgetModel &widget) {
	PlaySelectSound();
	capturing_ = true;
	capture_id_ = widget.id;
	capture_control_ = widget.control;
	capture_slot_ = widget.control_slot;
	capture_frame_ = 0;
}

void LayoutUiRenderer::AssignCapturedKey(int scancode) {
	if (scancode <= 0 || capture_control_ <= 0 || capture_control_ >= iKEY_MAX_ID) {
		return;
	}
	const int own = capture_control_ * iKEY_OBJECT_SIZE + capture_slot_;
	iSetControlCode(capture_control_, scancode, capture_slot_);
	// The legacy input_string removes the new key from every other action, so
	// one scancode never triggers two bindings.
	for (int id = 1; id < iKEY_MAX_ID; ++id) {
		for (int slot = 0; slot < iKEY_OBJECT_SIZE; ++slot) {
			const int index = id * iKEY_OBJECT_SIZE + slot;
			if (index != own && iGetControlCode(id, slot) == scancode) {
				iResetControlCode(id, slot);
			}
		}
	}
	iSaveControls();
	// Keep the legacy controls pages in sync when they are opened later.
	iInitControlObjects();
	capturing_ = false;
	capture_id_.clear();
	capture_frame_ = 0;
	RefreshKeyLabels();
	DecorateLabels();
}

void LayoutUiRenderer::DeleteBinding(const script::UiWidgetModel &widget) {
	if (widget.control <= 0 || widget.control >= iKEY_MAX_ID) {
		return;
	}
	PlaySelectSound();
	iResetControlCode(widget.control, widget.control_slot);
	if (capturing_ && capture_id_ == widget.id) {
		capturing_ = false;
		capture_id_.clear();
		capture_frame_ = 0;
	}
	iSaveControls();
	iInitControlObjects();
	RefreshKeyLabels();
	DecorateLabels();
}

void LayoutUiRenderer::BeginPress(
	const script::UiWidgetModel &widget,
	int target,
	int step,
	bool smooth,
	bool already_focused
) {
	if (widget.action.empty()) {
		return;
	}
	const auto scale = button_scales_.find(widget.id);
	if (scale == button_scales_.end()) {
		return;
	}
	// A click on a resting row still gets a press: start from the raised
	// height instead of leaving it engraved at -255. A right click on a
	// non-focused row instead rises over rise_obj's seven frames.
	if ((!smooth || already_focused) && scale->second < 0) {
		scale->second = 256;
	}
	press_id_ = widget.id;
	press_action_ = widget.action;
	press_target_ = target;
	press_step_ = std::max(1, step);
	press_smooth_ = smooth;
	int rise_frames = 0;
	if (smooth) {
		if (!already_focused) {
			rise_frames = 7;
		} else if (scale->second < 256) {
			// A right click during the hover rise should still reach the
			// raised state before hide_obj runs.
			rise_frames = (256 - scale->second + 72) / 73;
		}
	}
	press_rise_frames_ = rise_frames;
	press_smooth_frames_ = smooth ? 5 : 0;
	press_hold_frames_ = 0;
	press_hold_started_ = false;
	if (smooth) {
		auto level = button_smooth_.find(widget.id);
		if (level == button_smooth_.end()) {
			button_smooth_[widget.id] = 0;
		} else {
			level->second = 0;
		}
	}
}

void LayoutUiRenderer::RefreshKeyLabels() {
	for (script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.kind != "key" || widget.control <= 0 || widget.control >= iKEY_MAX_ID) {
			continue;
		}
		const int key = iGetControlCode(widget.control, widget.control_slot);
		const char *name = iGetKeyNameText(key, lang(), true);
		widget.label = name != nullptr ? name : "";
	}
}

bool LayoutUiRenderer::IsControlsMenu() const {
	return screen_.name == "controls";
}

bool LayoutUiRenderer::IsControlsPage() const {
	return screen_.name.rfind("controls_", 0) == 0;
}

void LayoutUiRenderer::ActivateAction(
	std::string_view raw_action,
	const script::UiActionPayload &raw_payload,
	bool play_sound
) {
	std::string action_storage(raw_action);
	script::UiActionPayload payload = raw_payload;
	if (action_storage.rfind("select_mode:", 0) == 0) {
		payload.has_name = true;
		payload.name = action_storage.substr(std::strlen("select_mode:"));
		action_storage = "select_mode";
	} else if (action_storage.rfind("select_mode_page:", 0) == 0) {
		payload.has_delta = true;
		try {
			payload.delta = std::stoi(action_storage.substr(std::strlen("select_mode_page:")));
		} catch (const std::exception &) {
			payload.delta = 1;
		}
		action_storage = "select_mode_page";
	}
	const std::string_view action = action_storage;
	if (play_sound) {
		PlaySelectSound();
	}
	script::UiActionResult result;
	if (engine_ != nullptr) {
		std::string error;
		if (!script::ActivateUiAction(*engine_, screen_.name, action, payload, &result, &error)) {
			SetStatus(error);
			return;
		}
	}
	// Without a live Lua session the C++ action mapping below still runs for
	// the source-first pause/save fallback; unknown actions are no-ops.
	if (action == "set_volume") {
		const bool music = payload.channel == "music";
		iSetOptionValue(music ? iMUSIC_VOLUME_CUR : iSOUND_VOLUME_CUR, payload.value);
		iHandleExtEvent(music ? iEXT_UPDATE_MUSIC_VOLUME : iEXT_UPDATE_SOUND_VOLUME);
		DecorateLabels();
	} else if (action == "set_fullscreen") {
		iSetOptionValue(iFULLSCREEN, payload.enabled ? 1 : 0);
		XGR_Obj.set_fullscreen(payload.enabled);
		DecorateLabels();
	} else if (action == "toggle_tutorial") {
		iSetOptionValue(iTUTORIAL_ON, iGetOptionValue(iTUTORIAL_ON) == 0 ? 1 : 0);
		iHandleExtEvent(iEXT_UPDATE_TUTORIAL_MODE);
		DecorateLabels();
	} else if (action == "cycle_resolution") {
		const int value = iGetOptionValue(iSCREEN_RESOLUTION) == 0 ? 1 : 0;
		iSetOptionValue(iSCREEN_RESOLUTION, value);
		iSetResolution(value);
		DecorateLabels();
	} else if (action == "toggle_fps") {
		iSetOptionValue(iFPS_60, iGetOptionValue(iFPS_60) == 0 ? 1 : 0);
		iHandleExtEvent(iEXT_UPDATE_FPS_MODE);
		DecorateLabels();
	} else if (action == "toggle_deform") {
		iSetOptionValue(iDESTR_MODE, iGetOptionValue(iDESTR_MODE) == 0 ? 1 : 0);
		DecorateLabels();
	} else if (action == "toggle_keep") {
		iSetOptionValue(iKEEP_MODE, iGetOptionValue(iKEEP_MODE) == 0 ? 1 : 0);
		iHandleExtEvent(iEXT_INIT_KEEP_OPTIONS);
		DecorateLabels();
	} else if (action == "toggle_fullscreen") {
		const int value = iGetOptionValue(iFULLSCREEN) == 0 ? 1 : 0;
		iSetOptionValue(iFULLSCREEN, value);
		XGR_Obj.set_fullscreen(value != 0);
		DecorateLabels();
	} else if (action == "toggle_sound") {
		iSetOptionValue(iSOUND_ON, iGetOptionValue(iSOUND_ON) == 0 ? 1 : 0);
		iHandleExtEvent(iEXT_UPDATE_SOUND_MODE);
		DecorateLabels();
	} else if (action == "toggle_music") {
		iSetOptionValue(iMUSIC_ON, iGetOptionValue(iMUSIC_ON) == 0 ? 1 : 0);
		iHandleExtEvent(iEXT_UPDATE_MUSIC_MODE);
		DecorateLabels();
	} else if (action == "toggle_panning") {
		// Legacy PanningTrig only flips the option; MainMenuRTO::Finit reads it
		// into SoundVolumePanning, so no immediate ext event is needed.
		iSetOptionValue(iPANNING_ON, iGetOptionValue(iPANNING_ON) == 0 ? 1 : 0);
		DecorateLabels();
	} else if (action == "toggle_engine_noise") {
		iSetOptionValue(iMECH_SOUND, iGetOptionValue(iMECH_SOUND) == 0 ? 1 : 0);
		DecorateLabels();
	} else if (action == "toggle_background") {
		iSetOptionValue(iBACK_SOUND, iGetOptionValue(iBACK_SOUND) == 0 ? 1 : 0);
		DecorateLabels();
	} else if (action == "reset") {
		iResetControls();
		iSaveControls();
		iInitControlObjects();
		RefreshKeyLabels();
		DecorateLabels();
	} else if (action == "toggle_auto_acceleration") {
		iSetOptionValue(iAUTO_ACCELERATION, iGetOptionValue(iAUTO_ACCELERATION) == 0 ? 1 : 0);
		// The original trigger also refreshed the keep-terrain option state.
		iHandleExtEvent(iEXT_INIT_KEEP_OPTIONS);
		DecorateLabels();
	} else if (action == "select_mode") {
		auto open_game_params = [](int base) {
			iHandleExtEvent(iEXT_SELECT_GAME, base);
			if (vangers::legacy::iscreen_dispatcher() == nullptr) {
				return;
			}
			const std::string screen_name = "Game Params " + std::to_string(base);
			auto *target =
				static_cast<iScreen *>(vangers::legacy::iscreen_dispatcher()->get_object(screen_name.c_str()));
			if (target != nullptr) {
				vangers::legacy::iscreen_dispatcher()->move2screen(target, 10);
			}
		};
		network_set_game_mode(payload.name.c_str());
		int base = network_game_mode_base_game_type(payload.name.c_str());
		if (base == HUNTAGE) {
			base = 3; // iMP_HUNTAGE parameter page
		} else if (base == MUSTODONT) {
			base = 4; // iMP_MUSTODONT parameter page
		} else if (base < 0 || base > 4) {
			base = 2; // PASSEMBLOSS
		}
		open_game_params(base);
	} else if (action == "select_mode_page") {
		ChangeGameModePage(payload.has_delta ? payload.delta : 1);
		return;
	} else if (action == "van_war" || action == "mechosoma" || action == "passembloss") {
		// Clear the mod override so the base flow builds a legacy config.
		network_set_game_mode("");
		if (!game_mode_rows_.empty() && screen_.name == "server_select_game" &&
			vangers::legacy::iscreen_dispatcher() != nullptr) {
			const int base = action == "van_war" ? 0 : (action == "mechosoma" ? 1 : 2);
			iHandleExtEvent(iEXT_SELECT_GAME, base);
			const std::string screen_name = "Game Params " + std::to_string(base);
			auto *target =
				static_cast<iScreen *>(vangers::legacy::iscreen_dispatcher()->get_object(screen_name.c_str()));
			if (target != nullptr) {
				vangers::legacy::iscreen_dispatcher()->move2screen(target, 10);
			}
		}
	} else if (action == "select") {
		if (!slots_[static_cast<std::size_t>(payload.slot)].present) {
			SetStatus(empty_slot_label_);
			return;
		}
		load_slot_ = payload.slot;
	} else if (action == "pause_resume") {
		pause_command_ = "resume";
	} else if (action == "pause_abort") {
		pause_command_ = "abort";
	} else if (action == "pause_sound_mode") {
		acsHandleExtEvent(ACS_CHANGE_SOUND_MODE);
	} else if (action == "pause_music_mode") {
		acsHandleExtEvent(ACS_CHANGE_MUSIC_MODE);
	} else if (action == "pause_tutorial_mode") {
		acsHandleExtEvent(ACS_CHANGE_TUTORIAL_MODE);
	} else if (action == "pause_autorun_mode") {
		acsHandleExtEvent(ACS_CHANGE_AUTORUN_MODE);
	} else if (action == "pause_sound_volume") {
		acsHandleExtEvent(ACS_SET_SOUND_VOLUME);
	} else if (action == "pause_music_volume") {
		acsHandleExtEvent(ACS_SET_MUSIC_VOLUME);
	} else if (action == "save_slot") {
		BeginSaveSlot(payload.slot);
	} else if (action == "save_ok") {
		// acsSaveData() commits an active string itself, then writes the file.
		acsHandleExtEvent(ACS_SAVE_GAME);
		save_command_ = "saved";
	} else if (action == "save_cancel") {
		save_command_ = "cancel";
	}
	if (screen_.name == "intro") {
		if (action == "next" && !AdvanceTextReader(1)) {
			// Next on the last page of Present starts the game.
			ActivateAction("play", script::UiActionPayload{});
		} else if (action == "prev") {
			AdvanceTextReader(-1);
		}
	}
	status_.clear();
	if (!result.screen.empty() && result.screen != screen_.name) {
		std::string load_error;
		if (!LoadScreen(result.screen, &load_error)) {
			SetStatus(load_error);
			return;
		}
	}
	if (!result.command.empty()) {
		UpdatePendingCommand(result.command);
	}
}

void LayoutUiRenderer::LoadSliders() {
	sliders_.clear();
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.kind != "slider") {
			continue;
		}
		auto state = std::make_unique<SliderState>();
		iScrollerElement &scroller = state->art;
		scroller.dir = I_RIGHT;
		scroller.space = 1;
		scroller.bmp_null_level = 120;
		scroller.null_level = widget.level >= 0 ? widget.level : 150;
		scroller.terrainNum = widget.terrain >= 0 ? widget.terrain : 4;
		scroller.scale = 256;
		scroller.scale_delta = 0;
		scroller.maxValue = widget.max_value > 0 ? widget.max_value : 26;
		const bool music = widget.id == "music_volume";
		const int current = iGetOptionValue(music ? iMUSIC_VOLUME_CUR : iSOUND_VOLUME_CUR);
		scroller.Value = std::min(scroller.maxValue, std::max(0, current));
		scroller.prevValue = scroller.Value;
		scroller.init_name("resource/iscreen/bitmap/snd_shp.bmp");
		scroller.init_size();
		scroller.load();
		sliders_[widget.id] = std::move(state);
	}
}

bool LayoutUiRenderer::EnsureMenuDecorations(std::string *error) {
	if (decorations_loaded_) {
		return true;
	}
	if (engine_ == nullptr) {
		if (error != nullptr) {
			*error = "UI renderer has no script engine";
		}
		return false;
	}
	script::UiScreenModel decorations;
	if (!script::LoadUiScreen(*engine_, "menu_decorations", &decorations, error)) {
		return false;
	}
	menu_decorations_ = std::move(decorations.widgets);
	decorations_loaded_ = true;
	return true;
}

void LayoutUiRenderer::MergeMenuDecorations() {
	std::string error;
	if (!EnsureMenuDecorations(&error)) {
		SetStatus("menu decorations: " + error);
		return;
	}
	screen_.widgets.insert(
		screen_.widgets.begin(), menu_decorations_.begin(), menu_decorations_.end()
	);
	if (screen_.name != "main_menu") {
		// The native global objects are clickable only on the Main Screen; on
		// subpages they are decorative and page rows keep the input. Keep the
		// image objects drawing (BuildLegacyWidgets ignores `visible` for
		// images) but hide the mixed-in widgets from hit testing.
		for (std::size_t index = 0; index < menu_decorations_.size(); ++index) {
			screen_.widgets[index].visible = false;
		}
	}
}

const script::UiWidgetModel *LayoutUiRenderer::DecorationAt(int x, int y) const {
	if (!decorations_loaded_ || screen_.name != "main_menu") {
		return nullptr;
	}
	const int logical_x = x + (escave_mode_ ? escave_offset_ : 0);
	for (auto widget = menu_decorations_.rbegin(); widget != menu_decorations_.rend(); ++widget) {
		if (!widget->visible) {
			continue;
		}
		if (logical_x >= widget->x && y >= widget->y && logical_x < widget->x + widget->w &&
			y < widget->y + widget->h) {
			return &*widget;
		}
	}
	return nullptr;
}

void LayoutUiRenderer::BuildLegacyWidgets() {
	legacy_widgets_.clear();
	if (engine_ == nullptr) {
		return;
	}
	int next_id = 1;
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.kind == "text_reader") {
			auto state = std::make_unique<LegacyWidgetState>();
			state->id = widget.id;
			state->text = true;
			state->reader = true;
			state->files = widget.files;
			state->titles = widget.titles;
			state->title_id = widget.title_id;
			state->page_lines = widget.page_lines > 0 ? widget.page_lines : 15;
			auto object = std::make_unique<iScreenObject>();
			object->ID = static_cast<short>(next_id++);
			object->PosY = widget.y;
			object->align_y = 0;
			object->align_x = LegacyAlignX(widget.align);
			object->align_x_offs = widget.align_offs;
			if (object->align_x == 0) {
				object->PosX = widget.x;
			}
			const int font = widget.font >= 0 ? widget.font : 0;
			const int space = widget.space >= 0 ? widget.space : 2;
			const int level = widget.level >= 0 ? widget.level : 200;
			const std::string placeholder(80, 'X');
			for (int line = 0; line < state->page_lines; ++line) {
				auto *element = new iS_StringElement;
				element->font = font;
				element->space = space;
				element->null_level = level;
				element->flags |= EL_TEXT_STRING;
				std::strncpy(element->string, placeholder.c_str(), iS_STR_LEN - 1);
				element->string[iS_STR_LEN - 1] = '\0';
				element->lY = static_cast<short>(line * (vangers::legacy::iscreen_font_table()[font]->SizeY + space));
				object->add_element(element);
				state->page_elements.push_back(element);
			}
			object->init();
			state->object = std::move(object);
			LoadTextReader(*state, 0, 0);
			legacy_widgets_.push_back(std::move(state));
			continue;
		}
		if (widget.kind == "text") {
			std::vector<std::string> lines;
			const std::string path = LocalizedTextPath(widget.file);
			if (!ReadTextFileLines(path, &lines)) {
				SetStatus("missing text: " + path);
				continue;
			}
			auto state = std::make_unique<LegacyWidgetState>();
			state->id = widget.id;
			state->text = true;
			auto object = std::make_unique<iScreenObject>();
			object->ID = static_cast<short>(next_id++);
			object->PosY = widget.y;
			object->align_y = 0;
			object->align_x = LegacyAlignX(widget.align);
			object->align_x_offs = widget.align_offs;
			if (object->align_x == 0) {
				object->PosX = widget.x;
			}
			const int font = widget.font >= 0 ? widget.font : 0;
			const int space = widget.space >= 0 ? widget.space : 2;
			const int level = widget.level >= 0 ? widget.level : 200;
			int line_y = 0;
			for (const std::string &line : lines) {
				auto *element = new iS_StringElement;
				element->font = font;
				element->space = space;
				element->null_level = level;
				element->flags |= EL_TEXT_STRING;
				std::strncpy(element->string, line.c_str(), iS_STR_LEN - 1);
				element->string[iS_STR_LEN - 1] = '\0';
				element->lY = static_cast<short>(line_y);
				line_y += vangers::legacy::iscreen_font_table()[font]->SizeY + space;
				object->add_element(element);
			}
			object->init();
			state->object = std::move(object);
			legacy_widgets_.push_back(std::move(state));
			continue;
		}
		if (widget.kind != "image") {
			continue;
		}
		if (!ResourceExists(widget.file)) {
			SetStatus("missing image: " + widget.file);
			continue;
		}
		auto state = std::make_unique<LegacyWidgetState>();
		state->id = widget.id;
		state->action = widget.action;
		auto object = std::make_unique<iScreenObject>();
		object->ID = static_cast<short>(next_id++);
		object->PosX = widget.obj_x >= 0 ? widget.obj_x : widget.x;
		object->PosY = widget.obj_y >= 0 ? widget.obj_y : widget.y;
		if (widget.shadow_size >= 0) {
			object->ShadowSize = widget.shadow_size;
		}
		auto *element = new iBitmapElement;
		element->terrainNum = widget.terrain;
		element->bmp_null_level = widget.bmp_level >= 0 ? widget.bmp_level : HFONT_NULL_LEVEL;
		element->null_level = widget.level >= 0 ? widget.level : 150;
		element->align_x = ALIGN_CENTER;
		element->align_y = ALIGN_CENTER;
		std::memset(element->fname, 0, 256);
		std::strncpy(element->fname, widget.file.c_str(), 255);
		object->add_element(element);
		object->init();
		element->load();
		state->object = std::move(object);
		legacy_widgets_.push_back(std::move(state));
	}
}

void LayoutUiRenderer::DrawLegacyImages() {
	if (escave_mode_ && vangers::legacy::iscreen_dispatcher() != nullptr && vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		// The original button event is playing: keep the legacy animation
		// visible instead of covering it with the resting layout bitmap.
		return;
	}
	for (auto &state : legacy_widgets_) {
		if (!state->text && state->object != nullptr) {
			if (decorations_loaded_ && state->id.rfind("Bug", 0) == 0) {
				// Menu decorations draw as a bottom layer before the page text.
				continue;
			}
			state->object->redraw();
		}
	}
}

void LayoutUiRenderer::DrawLegacyText() {
	for (auto &state : legacy_widgets_) {
		if (state->text && state->object != nullptr) {
			state->object->redraw();
		}
	}
}

void LayoutUiRenderer::StartLegacyAnimation(const script::UiWidgetModel &widget, bool smooth_only) {
	for (auto &state : legacy_widgets_) {
		if (state->id != widget.id || state->text || state->object == nullptr) {
			continue;
		}
		// The original ignores a second click until the current event ends.
		if (state->phase != 0) {
			return;
		}
		PlaySelectSound();
		iScreenObject *object = state->object.get();
		if (smooth_only) {
			StartLegacySmooth(object, 3, 5);
			state->phase = 3;
			state->frames = 5;
			return;
		}
		const int press_scale = widget.press_scale != 0 ? widget.press_scale : -200;
		object->HeightScaleDelta = (press_scale - object->curHeightScale) / 7;
		StartLegacySmooth(object, 2, 7);
		state->phase = 1;
		state->frames = 7;
		return;
	}
}

void LayoutUiRenderer::ActivateImage(std::string_view id) {
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.kind == "image" && std::string_view(widget.id) == id) {
			StartLegacyAnimation(widget);
			return;
		}
	}
}

bool LayoutUiRenderer::LoadTextReader(LegacyWidgetState &state, int text_index, int page) {
	if (text_index < 0 || text_index >= static_cast<int>(state.files.size())) {
		return false;
	}
	std::vector<std::string> lines;
	const std::string path = LocalizedTextPath(state.files[text_index]);
	if (!ReadTextFileAllLines(path, &lines)) {
		SetStatus("missing text: " + path);
		return false;
	}
	state.lines = std::move(lines);
	state.text_index = text_index;
	const int pages = std::max(
		1, (static_cast<int>(state.lines.size()) + state.page_lines - 1) / state.page_lines
	);
	if (page < 0) {
		page = pages - 1;
	}
	state.page = std::min(pages - 1, std::max(0, page));
	UpdateTextReaderPage(state);
	UpdateTextReaderTitle(state);
	return true;
}

void LayoutUiRenderer::UpdateTextReaderPage(LegacyWidgetState &state) {
	const int start = state.page * state.page_lines;
	for (int index = 0; index < static_cast<int>(state.page_elements.size()); ++index) {
		iS_StringElement *element = state.page_elements[static_cast<std::size_t>(index)];
		const int line = start + index;
		std::string text(" ");
		if (line < static_cast<int>(state.lines.size())) {
			text = state.lines[static_cast<std::size_t>(line)];
		}
		std::strncpy(element->string, text.c_str(), iS_STR_LEN - 1);
		element->string[iS_STR_LEN - 1] = '\0';
		element->init_size();
		element->init_align();
	}
}

void LayoutUiRenderer::UpdateTextReaderTitle(LegacyWidgetState &state) {
	if (state.title_id.empty() || engine_ == nullptr ||
		state.text_index >= static_cast<int>(state.titles.size())) {
		return;
	}
	std::string text;
	std::string error;
	if (!script::LookupUiText(*engine_, state.titles[state.text_index], &text, &error)) {
		SetStatus(error);
		return;
	}
	const std::string encoded = settings::utf8_to_cp866(text);
	for (script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.id == state.title_id) {
			widget.label = encoded;
			break;
		}
	}
}

bool LayoutUiRenderer::AdvanceTextReader(int delta) {
	for (auto &state : legacy_widgets_) {
		if (!state->reader) {
			continue;
		}
		const int pages = std::max(
			1, (static_cast<int>(state->lines.size()) + state->page_lines - 1) / state->page_lines
		);
		if (delta > 0) {
			if (state->page + 1 < pages) {
				++state->page;
				UpdateTextReaderPage(*state);
				return true;
			}
			if (state->text_index + 1 < static_cast<int>(state->files.size())) {
				LoadTextReader(*state, state->text_index + 1, 0);
				return true;
			}
			// End of the last text starts the game, like the legacy end trap.
			return false;
		}
		if (state->page > 0) {
			--state->page;
			UpdateTextReaderPage(*state);
			return true;
		}
		if (state->text_index > 0) {
			LoadTextReader(*state, state->text_index - 1, -1);
			return true;
		}
		// Already at the first page: the original cannot go further back.
		return true;
	}
	return true;
}

void LayoutUiRenderer::ChangeListSelection(int delta) {
	if (screen_.name != "load_menu") {
		return;
	}
	const int count = static_cast<int>(slots_.size());
	const int previous = list_index_;
	list_index_ = std::max(0, std::min(count - 1, list_index_ + delta));
	if (list_index_ != previous) {
		PlaySelectSound();
	}
}

void LayoutUiRenderer::UpdatePendingCommand(std::string command) {
	pending_command_ = std::move(command);
}

void LayoutUiRenderer::LoadDynamicLabels() {
	if (engine_ == nullptr) {
		// Scripting-off fallback: the pause/save screens still need their
		// catalog labels even when the live Lua session is unavailable.
		const bool russian = lang() == RUSSIAN;
		std::string text;
		if (LookupAcsFallbackText("load.empty", russian, &text)) {
			empty_slot_label_ = settings::utf8_to_cp866(text);
		}
		if (LookupAcsFallbackText("load.unnamed", russian, &text)) {
			unnamed_save_label_ = settings::utf8_to_cp866(text);
		}
		if (LookupAcsFallbackText("graphics.on", russian, &text)) {
			on_label_ = settings::utf8_to_cp866(text);
		}
		if (LookupAcsFallbackText("graphics.off", russian, &text)) {
			off_label_ = settings::utf8_to_cp866(text);
		}
		if (LookupAcsFallbackText("controls.on", russian, &text)) {
			controls_on_label_ = settings::utf8_to_cp866(text);
		}
		if (LookupAcsFallbackText("controls.off", russian, &text)) {
			controls_off_label_ = settings::utf8_to_cp866(text);
		}
		return;
	}
	std::string text;
	std::string error;
	if (script::LookupUiText(*engine_, "load.empty", &text, &error)) {
		empty_slot_label_ = settings::utf8_to_cp866(text);
	}
	if (script::LookupUiText(*engine_, "load.unnamed", &text, &error)) {
		unnamed_save_label_ = settings::utf8_to_cp866(text);
	}
	if (script::LookupUiText(*engine_, "graphics.on", &text, &error)) {
		on_label_ = settings::utf8_to_cp866(text);
	}
	if (script::LookupUiText(*engine_, "graphics.off", &text, &error)) {
		off_label_ = settings::utf8_to_cp866(text);
	}
	if (script::LookupUiText(*engine_, "controls.on", &text, &error)) {
		controls_on_label_ = settings::utf8_to_cp866(text);
	}
	if (script::LookupUiText(*engine_, "controls.off", &text, &error)) {
		controls_off_label_ = settings::utf8_to_cp866(text);
	}
}

void LayoutUiRenderer::RefreshSlots() {
	for (std::size_t index = 0; index < slots_.size(); ++index) {
		UiSaveSlot &slot = slots_[index];
		slot = UiSaveSlot{};
		slot.label = empty_slot_label_;
		std::string path = "savegame/save";
		if (index < 10) {
			path += "0";
		}
		path += std::to_string(index);
		path += ".dat";
		std::ifstream stream(path, std::ios::binary);
		if (!stream) {
			continue;
		}
		std::int32_t header = 0;
		stream.read(reinterpret_cast<char *>(&header), sizeof(header));
		if (!stream) {
			continue;
		}
		const int name_length = header & 0xFF;
		const int time_length = (header >> 16) & 0xFF;
		if (name_length <= 0 || name_length > 255 || time_length < 0 || time_length > 255) {
			continue;
		}
		std::string name(static_cast<std::size_t>(name_length), '\0');
		stream.read(name.data(), name_length);
		if (!stream) {
			continue;
		}
		std::string time(static_cast<std::size_t>(time_length), '\0');
		if (time_length > 0) {
			stream.read(time.data(), time_length);
			if (!stream) {
				continue;
			}
		}
		name = CleanSlotText(std::move(name));
		time = CleanSlotText(std::move(time));
		if (name.empty()) {
			name = unnamed_save_label_;
		}
		slot.present = true;
		slot.label = name;
		slot.time = time;
	}
}

void LayoutUiRenderer::DecorateLabels() {
	if (screen_.name == "sound") {
		for (script::UiWidgetModel &widget : screen_.widgets) {
			if (widget.kind != "button") {
				continue;
			}
			int option = -1;
			if (widget.id == "sound_effects") {
				option = iSOUND_ON;
			} else if (widget.id == "music") {
				option = iMUSIC_ON;
			} else if (widget.id == "panning") {
				option = iPANNING_ON;
			} else if (widget.id == "engine_noise") {
				option = iMECH_SOUND;
			} else if (widget.id == "background") {
				option = iBACK_SOUND;
			}
			if (option >= 0) {
				widget.label = iGetOptionValue(option) == 0 ? on_label_ : off_label_;
			}
		}
		return;
	}
	if (screen_.name == "settings") {
		for (script::UiWidgetModel &widget : screen_.widgets) {
			if (widget.kind != "button") {
				continue;
			}
			if (widget.id == "music" || widget.id == "sound") {
				const bool music = widget.id == "music";
				const int maximum =
					std::max(1, iGetOptionValue(music ? iMUSIC_VOLUME_MAX : iSOUND_VOLUME_MAX));
				const int current = iGetOptionValue(music ? iMUSIC_VOLUME_CUR : iSOUND_VOLUME_CUR);
				const int percent = std::min(100, std::max(0, current * 100 / maximum));
				widget.label += ": " + std::to_string(percent) + "%";
			} else if (widget.id == "fullscreen") {
				widget.label += iGetOptionValue(iFULLSCREEN) != 0 ? ": On" : ": Off";
			}
		}
		return;
	}
	if (IsControlsPage()) {
		for (script::UiWidgetModel &widget : screen_.widgets) {
			if (widget.id == "auto_acceleration") {
				widget.label = iGetOptionValue(iAUTO_ACCELERATION) != 0 ? controls_on_label_
																		: controls_off_label_;
			}
		}
		return;
	}
	if (screen_.name == "graphics") {
		for (script::UiWidgetModel &widget : screen_.widgets) {
			if (widget.id == "tutorial") {
				widget.label = iGetOptionValue(iTUTORIAL_ON) != 0 ? on_label_ : off_label_;
			} else if (widget.id == "resolution") {
				widget.label = iGetOptionValue(iSCREEN_RESOLUTION) != 0 ? "1280x720" : "800x600";
			} else if (widget.id == "fps") {
				widget.label = iGetOptionValue(iFPS_60) != 0 ? "60" : "20";
			} else if (widget.id == "deform") {
				widget.label = iGetOptionValue(iDESTR_MODE) != 0 ? on_label_ : off_label_;
			} else if (widget.id == "keep") {
				widget.label = iGetOptionValue(iKEEP_MODE) != 0 ? on_label_ : off_label_;
			} else if (widget.id == "fullscreen") {
				widget.label = iGetOptionValue(iFULLSCREEN) != 0 ? on_label_ : off_label_;
			}
		}
	}
}

void LayoutUiRenderer::SetStatus(std::string message) {
	status_ = TrimMessage(std::move(message));
}

int LayoutUiRenderer::ScaleX(int value) const {
	return (value * I_RES_X + screen_.width / 2) / screen_.width;
}

int LayoutUiRenderer::ScaleY(int value) const {
	return (value * I_RES_Y + screen_.height / 2) / screen_.height;
}

int LayoutUiRenderer::LogicalX(int value) const {
	// XGR_MouseFnc converts window coordinates into the scaled 800x600 iscreen
	// space, which is also the layout's coordinate space. No second scaling is
	// needed here; only clamp to the screen bounds.
	return std::max(0, std::min(screen_.width - 1, value));
}

int LayoutUiRenderer::LogicalY(int value) const {
	return std::max(0, std::min(screen_.height - 1, value));
}

int LayoutUiRenderer::WindowX(int value) const {
	// Test helpers speak the same 800x600 layout coordinates as the real input
	// path after XGR_MouseFnc's conversion.
	return std::max(0, std::min(screen_.width - 1, value));
}

int LayoutUiRenderer::WindowY(int value) const {
	return std::max(0, std::min(screen_.height - 1, value));
}

void LayoutUiRenderer::CaptureBackground() {
	constexpr int rows = 600;
	background_heights_.assign(static_cast<std::size_t>(rows) * H2_SIZE, 0);
	background_colors_.assign(static_cast<std::size_t>(rows) * H_SIZE, 0);
	for (int y = 0; y < rows; ++y) {
		if (ivMap->lineT[y] != nullptr) {
			std::memcpy(
				&background_heights_[static_cast<std::size_t>(y) * H2_SIZE],
				ivMap->lineT[y],
				H2_SIZE
			);
		}
		if (ivMap->lineTcolor[y] != nullptr) {
			std::memcpy(
				&background_colors_[static_cast<std::size_t>(y) * H_SIZE],
				ivMap->lineTcolor[y],
				H_SIZE
			);
		}
	}
	has_background_ = true;
}

void LayoutUiRenderer::RestoreBackground() {
	if (!has_background_ || ivMap == nullptr) {
		return;
	}
	constexpr int rows = 600;
	for (int y = 0; y < rows; ++y) {
		if (ivMap->lineT[y] != nullptr) {
			std::memcpy(
				ivMap->lineT[y],
				&background_heights_[static_cast<std::size_t>(y) * H2_SIZE],
				H2_SIZE
			);
		}
		if (ivMap->lineTcolor[y] != nullptr) {
			std::memcpy(
				ivMap->lineTcolor[y],
				&background_colors_[static_cast<std::size_t>(y) * H_SIZE],
				H_SIZE
			);
		}
	}
}

void LayoutUiRenderer::DrawMenuDecorationImages() {
	if (!decorations_loaded_) {
		return;
	}
	for (const auto &state : legacy_widgets_) {
		if (state->text || state->object == nullptr || state->id.rfind("Bug", 0) != 0) {
			continue;
		}
		state->object->redraw();
	}
}

void LayoutUiRenderer::DrawGlobalObjects() { // Global objects (menu bugs/logos) belong to the
											 // legacy renderer, not to a
	// screen definition. They are drawn over the restored map before the
	// screen's own objects, matching iScreenDispatcher::redraw order.
	if (vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->ObjHeap == nullptr) {
		return;
	}
	iScreenObject *object = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->ObjHeap->last;
	while (object != nullptr) {
		// The menu decorations are layout-owned now; don't draw the native
		// copies over the image widgets.
		if (!decorations_loaded_ || object->ID_ptr.rfind("Bug", 0) != 0) {
			object->redraw();
		}
		object = (iScreenObject *)object->prev;
	}
}

void LayoutUiRenderer::Render() {
	if (capturing_) {
		++capture_frame_;
	}
	if (escave_mode_) {
		// iQuantSecond already advanced the legacy escave events; don't run
		// EventQuant twice per frame.
		RenderEscave();
		CompleteGameModePressIfReady();
		return;
	}
	AdvanceAnimations();
	RestoreBackground();
	// Restore the heightmap background produced by ivMap. Keeping put_map as
	// the first operation means Lua/TOML only place widgets over the existing
	// C++ renderer; they never replace the terrain rendering itself.
	vangers::legacy::screen_offs() = 0;
	vangers::legacy::screen_offs_delta() = 0;
	put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);

	DrawGlobalObjects();
	DrawMenuDecorationImages();
	DrawScreenWidgets();

	// Terrain bitmaps write heights, exactly like the legacy bitmap elements,
	// so they belong before the color pass below.
	DrawLegacyImages();

	// i_terrPutStr writes heights into ivMap->lineT. Rebuild the color lines for
	// the whole visible map and copy them to the 8-bit screen buffer, so this
	// frame shows the new labels instead of the previous screen.
	iregRender(0, 0, I_RES_X, I_RES_Y);
	put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);

	// S-string text writes palette colors directly (put_buf2col), so the
	// legacy text blocks must draw after the full color pass.
	DrawLegacyText();

	if (!status_.empty()) {
		iPutStr(
			ScaleX(24),
			ScaleY(screen_.height - 24),
			0,
			reinterpret_cast<unsigned char *>(const_cast<char *>(status_.c_str())),
			0,
			256,
			5,
			255,
			0
		);
	}
}

bool LayoutUiRenderer::NativeWidgetState(
	const script::UiWidgetModel &widget,
	int *scale,
	int *smooth
) const {
	if (widget.native_object.empty() || escave_screen_ == nullptr) {
		return false;
	}
	// The converted page keeps the native iScreen object for selection,
	// keyboard navigation and the original press events. Only the pixels move
	// to the layout: read the live height scale and dissolve level so the text
	// follows the same animation state as the native object.
	iScreenObject *object =
		static_cast<iScreenObject *>(escave_screen_->get_object(widget.native_object.c_str()));
	if (object == nullptr) {
		return false;
	}
	*scale = object->curHeightScale;
	*smooth = object->SmoothLevel;
	return true;
}

bool LayoutUiRenderer::NativeWidgetTerrain(
	const script::UiWidgetModel &widget,
	int *terrain
) const {
	if (!widget.native_terrain || widget.native_object.empty() || escave_screen_ == nullptr) {
		return false;
	}
	iScreenObject *object =
		static_cast<iScreenObject *>(escave_screen_->get_object(widget.native_object.c_str()));
	if (object == nullptr) {
		return false;
	}
	iScreenElement *element = (iScreenElement *)object->ElementList->last;
	while (element != nullptr) {
		if (element->type == I_STRING_ELEM && (element->flags & EL_NO_REDRAW) == 0) {
			// The host proxy rows disable themselves by clearing the element
			// terrain; the native draw then falls back to palette text.
			*terrain = element->terrainNum;
			return true;
		}
		element = (iScreenElement *)element->prev;
	}
	return false;
}

bool LayoutUiRenderer::NativeWidgetTextX(const script::UiWidgetModel &widget, int *x) const {
	if (!widget.native_center || widget.native_object.empty() || escave_screen_ == nullptr) {
		return false;
	}
	iScreenObject *object =
		static_cast<iScreenObject *>(escave_screen_->get_object(widget.native_object.c_str()));
	if (object == nullptr) {
		return false;
	}
	iScreenElement *element = (iScreenElement *)object->ElementList->last;
	while (element != nullptr) {
		if (element->type == I_STRING_ELEM && (element->flags & EL_NO_REDRAW) == 0) {
			// The native draw places the visible string at PosX + element lX.
			// Trigger states center themselves inside the widest state, so the
			// element x already contains the language/state-dependent offset.
			*x = object->PosX + element->lX;
			return true;
		}
		element = (iScreenElement *)element->prev;
	}
	return false;
}

bool LayoutUiRenderer::NativeWidgetText(
	const script::UiWidgetModel &widget,
	std::string *text
) const {
	if (!widget.native_text || widget.native_object.empty() || escave_screen_ == nullptr) {
		return false;
	}
	iScreenObject *object =
		static_cast<iScreenObject *>(escave_screen_->get_object(widget.native_object.c_str()));
	if (object == nullptr) {
		return false;
	}
	// Trigger objects keep one state element visible and mark the rest with
	// EL_NO_REDRAW; inputs keep a single live string. Read the element that the
	// native object would draw this frame so the layout shows the same text.
	iScreenElement *element = (iScreenElement *)object->ElementList->last;
	while (element != nullptr) {
		if (element->type == I_STRING_ELEM && (element->flags & EL_NO_REDRAW) == 0) {
			const char *string = ((iStringElement *)element)->string;
			*text = string != nullptr ? string : "";
			return true;
		}
		element = (iScreenElement *)element->prev;
	}
	return false;
}

void LayoutUiRenderer::DrawScreenWidgets(std::string_view only_prefix) {
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (!widget.visible) {
			continue;
		}
		if (!only_prefix.empty() && widget.id.rfind(only_prefix, 0) != 0) {
			continue;
		}
		const int x = escave_mode_ ? widget.x : ScaleX(widget.x);
		const int y = escave_mode_ ? widget.y : ScaleY(widget.y);
		const int w = escave_mode_ ? widget.w : ScaleX(widget.x + widget.w) - x;
		const int h = escave_mode_ ? widget.h : ScaleY(widget.y + widget.h) - y;
		if (widget.kind == "list") {
			RenderList(widget, x, y, w, h);
			continue;
		}
		if (widget.kind == "slider") {
			RenderSlider(widget, x, y);
			continue;
		}
		if (widget.kind == "panel" || widget.kind == "image") {
			// Panels/images are reserved for legacy art assets. The current
			// screens keep the heightmap visible and draw only text.
			continue;
		}
		std::string label = widget.label;
		std::string native_label;
		if (NativeWidgetText(widget, &native_label)) {
			label = std::move(native_label);
		}
		if (capturing_ && capture_id_ == widget.id && ((capture_frame_ / 8) & 1) == 0) {
			// The legacy input_string shows the old key name with a blinking
			// underscore until the next key arrives.
			label += "_";
		}
		if (label.empty()) {
			continue;
		}
		const bool focused = widget.id == focused_ && widget.kind == "button";
		const bool mode_row =
			widget.action.rfind("select_mode:", 0) == 0 ||
			(!game_mode_rows_.empty() && IsBaseGameModeAction(widget.action));
		const bool mode_focused =
			mode_row && !game_mode_focus_.empty() && widget.id == game_mode_focus_;
		const int font = widget.font >= 0 ? widget.font : 1;
		int terrain = widget.terrain >= 0 ? widget.terrain : -1;
		int native_terrain = 0;
		if (NativeWidgetTerrain(widget, &native_terrain)) {
			terrain = native_terrain;
		}
		if (mode_row) {
			// Match the native Select Game rows: terrain text at its rest level,
			// engraved when unfocused and raised when focused.
			terrain = 2;
		}
		int level = widget.level >= 0 ? widget.level : 150;
		if (mode_row) {
			level = 150;
		}
		int text_y = y;
		if (escave_mode_ && widget.align_y != "top") {
			const int font_height =
				vangers::legacy::hfont_table() != nullptr && vangers::legacy::hfont_table()[font] != nullptr ? vangers::legacy::hfont_table()[font]->SizeY : 0;
			text_y = widget.align_y == "bottom" ? I_RES_Y - font_height + widget.align_offs_y
												: (I_RES_Y - font_height) / 2 + widget.align_offs_y;
		}
		int scale = widget.scale > 0 ? widget.scale : 256;
		if (mode_row) {
			const auto animated = game_mode_scales_.find(widget.id);
			scale = animated != game_mode_scales_.end()
						? animated->second
						: (mode_focused ? 256 : I_UNSELECT_SCALE);
		}
		int smooth = 0;
		if (widget.kind == "button") {
			// Only legacy selectable objects rest engraved in the terrain
			// (I_UNSELECT_SCALE) and rise to full height when focused.
			const auto animation = button_scales_.find(widget.id);
			if (animation != button_scales_.end()) {
				scale = animation->second;
			}
			const auto dissolve = button_smooth_.find(widget.id);
			if (dissolve != button_smooth_.end()) {
				smooth = dissolve->second;
			}
			// The right-click hide event lowers the row to zero height; at that
			// point it is gone until the action changes the screen. Left clicks
			// keep drawing the negative height so the row is pressed into the
			// terrain instead of vanishing.
			if (press_smooth_ && press_id_ == widget.id && scale <= 0) {
				continue;
			}
		}
		int native_scale = 0;
		int native_smooth = 0;
		if (!mode_row && NativeWidgetState(widget, &native_scale, &native_smooth)) {
			scale = native_scale;
			smooth = native_smooth;
		}
		const int space = widget.space >= 0 ? widget.space : 5;
		const int text_width = iStrLen(
			reinterpret_cast<unsigned char *>(const_cast<char *>(label.c_str())), font, space
		);
		int text_x = x + widget.align_offs;
		if (widget.align == "center") {
			text_x = x + (w - text_width) / 2 + widget.align_offs;
		} else if (widget.align == "right") {
			text_x = x + w - text_width + widget.align_offs;
		}
		if (!widget.alt_label.empty()) {
			// The original trigger object is as wide as its widest state and
			// centers the active state inside it.
			const int alt_width = iStrLen(
				reinterpret_cast<unsigned char *>(const_cast<char *>(widget.alt_label.c_str())),
				font,
				space
			);
			if (alt_width > text_width) {
				text_x += (alt_width - text_width) / 2;
			}
		}
		int native_text_x = 0;
		if (NativeWidgetTextX(widget, &native_text_x)) {
			text_x = native_text_x;
		}
		if (terrain >= 0) {
			if (smooth > 0) {
				PutSmoothTerrainStr(
					text_x, text_y, font, label, scale, space, level, terrain, smooth
				);
			} else {
				i_terrPutStr(
					text_x,
					text_y,
					font,
					reinterpret_cast<unsigned char *>(const_cast<char *>(label.c_str())),
					0,
					scale,
					space,
					level,
					0,
					terrain
				);
			}
		} else {
			iPutStr(
				text_x,
				text_y,
				font,
				reinterpret_cast<unsigned char *>(const_cast<char *>(label.c_str())),
				0,
				scale,
				space,
				level,
				0
			);
		}
	}
}

void LayoutUiRenderer::RenderEscave() {
	if (vangers::legacy::iscreen_dispatcher() == nullptr || escave_screen_ == nullptr) {
		return;
	}
	if (escave_shop_page_) {
		// The shop keeps ActInt's AVI preview and item matrices on screen. Do
		// not restore/repaint the map here: the legacy frame is already drawn
		// by iQuantSecond, so only the resting layout buttons are overlaid.
		DrawLegacyImages();
		DrawLegacyText();
		return;
	}
	AdvanceGameModeAnimations();
	// Restore the clean location art; the legacy screen objects then draw the
	// panels and the currently active button animation over it.
	RestoreBackground();
	vangers::legacy::screen_offs() = escave_screen_->ScreenOffs;
	vangers::legacy::screen_offs_delta() = 0;
	put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);
	if (escave_draw_globals_) {
		// Menu subpages still show the global bugs/logos. They are drawn
		// before the page objects, matching the native dispatcher order.
		DrawGlobalObjects();
		DrawMenuDecorationImages();
	}
	if (native_page_) {
		// The native page still runs the original selection/press/transition
		// events. While one of those events owns the frame, draw the native
		// objects so the scale/smooth/hold animation is exactly the original.
		// Resting frames are layout widgets; their live height/smooth values
		// come from the native object bound to each row.
		if (vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr || (vangers::legacy::iscreen_dispatcher()->flags & SD_INPUT_STRING) != 0) {
			escave_screen_->redraw(0);
			if (screen_.name == "server_select_game" && !game_mode_rows_.empty()) {
				// Keep the injected mod rows and pager visible while a native
				// base-row event animates; otherwise they blink out during the
				// selection/press frames.
				DrawScreenWidgets(kGameModeWidgetPrefix);
			}
		} else {
			DrawScreenWidgets();
			DrawLegacyImages();
		}
		iregRender(vangers::legacy::screen_offs(), 0, vangers::legacy::screen_offs() + I_RES_X, I_RES_Y);
		put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);
		DrawLegacyText();
		return;
	}
	escave_screen_->redraw(0);
	// The layout bitmaps are the resting chrome. During a legacy button event
	// DrawLegacyImages keeps them hidden so the original animation is visible.
	DrawLegacyImages();
	iregRender(vangers::legacy::screen_offs(), 0, vangers::legacy::screen_offs() + I_RES_X, I_RES_Y);
	put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);
	DrawLegacyText();
}

void LayoutUiRenderer::RenderList(const script::UiWidgetModel &widget, int x, int y, int w, int h) {
	if (widget.id != "slots") {
		if (!widget.label.empty()) {
			iPutStr(
				x,
				y,
				widget.font >= 0 ? widget.font : 1,
				reinterpret_cast<unsigned char *>(const_cast<char *>(widget.label.c_str())),
				0,
				widget.scale > 0 ? widget.scale : 256,
				widget.space >= 0 ? widget.space : 5,
				widget.level >= 0 ? widget.level : 150,
				0
			);
		}
		return;
	}
	const int rows = static_cast<int>(slots_.size());
	const int row_height =
		widget.row_height > 0 ? ScaleY(widget.row_height) : h / std::max(1, rows);
	const int font = widget.font >= 0 ? widget.font : 1;
	const int space = widget.space >= 0 ? widget.space : 5;
	const int level = widget.level >= 0 ? widget.level : 150;
	const int terrain = widget.terrain >= 0 ? widget.terrain : 2;
	const int center_x = x + w / 2;
	for (int row = 0; row < rows; ++row) {
		const int row_y = y + row * row_height;
		const bool selected = row == list_index_;
		const UiSaveSlot &slot = slots_[static_cast<std::size_t>(row)];
		const int scale = selected ? 288 : (widget.scale > 0 ? widget.scale : 256);
		// The legacy Loading screen has two independently centred columns:
		// the save name (or EMPTY SLOT) at -190 and its time at +180.
		const std::string left = slot.present ? slot.label : empty_slot_label_;
		const std::string right = slot.present ? slot.time : std::string();
		const int left_width = iStrLen(
			reinterpret_cast<unsigned char *>(const_cast<char *>(left.c_str())), font, space
		);
		i_terrPutStr(
			center_x + widget.align_offs - left_width / 2,
			row_y,
			font,
			reinterpret_cast<unsigned char *>(const_cast<char *>(left.c_str())),
			0,
			scale,
			space,
			level,
			0,
			terrain
		);
		if (!right.empty()) {
			const int right_width = iStrLen(
				reinterpret_cast<unsigned char *>(const_cast<char *>(right.c_str())), font, space
			);
			i_terrPutStr(
				center_x + 180 - right_width / 2,
				row_y,
				font,
				reinterpret_cast<unsigned char *>(const_cast<char *>(right.c_str())),
				0,
				scale,
				space,
				level,
				0,
				terrain
			);
		}
	}
}

void LayoutUiRenderer::RenderSlider(const script::UiWidgetModel &widget, int x, int y) {
	const auto slider = sliders_.find(widget.id);
	if (slider == sliders_.end()) {
		return;
	}
	iScrollerElement &art = slider->second->art;
	const bool music = widget.id == "music_volume";
	const int maximum = widget.max_value > 0 ? widget.max_value : art.maxValue;
	const int current = iGetOptionValue(music ? iMUSIC_VOLUME_CUR : iSOUND_VOLUME_CUR);
	art.maxValue = maximum;
	art.Value = std::min(maximum, std::max(0, current));
	art.prevValue = art.Value;
	art.scale = 256;
	art.scale_delta = 0;
	// The element draws the segmented bar from its own x/y; the layout only
	// positions the original snd_shp cells.
	art.redraw(x, y, 256, 0, 0);
}

bool LayoutUiRenderer::ActivateForTest(
	std::string_view action,
	const script::UiActionPayload &payload,
	std::string *command,
	std::string *error
) {
	if (!active_) {
		if (error != nullptr) {
			*error = "layout UI is not active";
		}
		return false;
	}
	status_.clear();
	ActivateAction(action, payload);
	if (!status_.empty()) {
		if (error != nullptr) {
			*error = status_;
		}
		return false;
	}
	if (command != nullptr) {
		*command = pending_command_;
	}
	pending_command_.clear();
	return true;
}

void LayoutUiRenderer::FocusForTest(int delta) {
	FocusNext(delta);
}

void LayoutUiRenderer::HoverForTest(int x, int y) {
	const int window_x = WindowX(x);
	const int window_y = WindowY(y);
	if (escave_mode_ && screen_.name == "server_select_game" && !game_mode_rows_.empty()) {
		HandleLiveInput(-3, window_x, window_y);
		return;
	}
	// Run the same path as OS input: convert layout coordinates into presented
	// window coordinates and let Hover convert them back.
	Hover(window_x, window_y);
}

void LayoutUiRenderer::ClickForTest(int x, int y) {
	const int window_x = WindowX(x);
	const int window_y = WindowY(y);
	if (!decorations_loaded_ && screen_.name == "main_menu" && vangers::legacy::iscreen_dispatcher() != nullptr &&
		DecorativeObjectAt(vangers::legacy::iscreen_dispatcher(), window_x, window_y)) {
		vangers::legacy::screen_offs() = 0;
		vangers::legacy::mouse_x() = window_x;
		vangers::legacy::mouse_y() = window_y;
		vangers::legacy::iscreen_dispatcher()->CheckScanCode(-1);
		if (vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
			return;
		}
	}
	HandleClick(window_x, window_y);
}

void LayoutUiRenderer::RightClickForTest(int x, int y) {
	const int window_x = WindowX(x);
	const int window_y = WindowY(y);
	if (!decorations_loaded_ && screen_.name == "main_menu" && vangers::legacy::iscreen_dispatcher() != nullptr &&
		DecorativeObjectAt(vangers::legacy::iscreen_dispatcher(), window_x, window_y)) {
		vangers::legacy::screen_offs() = 0;
		vangers::legacy::mouse_x() = window_x;
		vangers::legacy::mouse_y() = window_y;
		vangers::legacy::iscreen_dispatcher()->CheckScanCode(-2);
		if (vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
			return;
		}
	}
	HandleRightClick(window_x, window_y);
}

void LayoutUiRenderer::KeyForTest(int scancode) {
	if (escave_mode_ && screen_.name == "server_select_game" && !game_mode_rows_.empty()) {
		HandleLiveInput(scancode, 0, 0);
		return;
	}
	HandleKey(scancode);
}

void LayoutUiRenderer::FrameForTest() {
	Render();
}

void LayoutUiRenderer::SetTestMode(bool enabled) {
	test_mode_ = enabled;
}

void LayoutUiRenderer::PauseKeyForTest(int scancode) {
	if (pause_mode_) {
		HandlePauseKey(scancode);
	}
}

void LayoutUiRenderer::PauseClickForTest(int x, int y) {
	if (pause_mode_) {
		HandlePauseClick(x, y);
	}
}

void LayoutUiRenderer::PauseActivateForTest(std::string_view id) {
	if (!pause_mode_) {
		return;
	}
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.id == id && !widget.action.empty()) {
			ActivateAction(widget.action, script::UiActionPayload{}, false);
			return;
		}
	}
}

void LayoutUiRenderer::PauseSetScrollerForTest(std::string_view id, int value) {
	if (!pause_mode_) {
		return;
	}
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		if (widget.id != id || widget.action.empty()) {
			continue;
		}
		const auto object = pause_objects_.find(widget.id);
		if (object == pause_objects_.end() || object->second == nullptr ||
			object->second->type != ACS_SCROLLER_OBJ) {
			return;
		}
		auto *scroller = static_cast<aciScreenScroller *>(object->second);
		scroller->CurValue = std::min(scroller->MaxValue, std::max(0, value));
		scroller->flags |= ACS_REDRAW_OBJECT;
		script::UiActionPayload payload;
		payload.has_value = true;
		payload.value = scroller->CurValue;
		ActivateAction(widget.action, payload, false);
		return;
	}
}

void LayoutUiRenderer::PlaySelectSound() {
	if (test_mode_) {
		return;
	}
	SOUND_SELECT();
}

std::string LayoutUiRenderer::DumpForTest() const {
	std::ostringstream out;
	out << "screen=" << screen_.name << '\n';
	out << "focus=" << focused_ << '\n';
	out << "list_index=" << list_index_ << '\n';
	out << "status=" << status_ << '\n';
	out << "command=" << pending_command_ << '\n';
	out << "capture=" << (capturing_ ? capture_id_ : "") << '\n';
	out << "press=" << press_id_ << ",target=" << press_target_ << '\n';
	for (const script::UiWidgetModel &widget : screen_.widgets) {
		const int font = widget.font >= 0 ? widget.font : 1;
		const int space = widget.space >= 0 ? widget.space : 5;
		const int width = iStrLen(
			reinterpret_cast<unsigned char *>(const_cast<char *>(widget.label.c_str())), font, space
		);
		int scale = widget.scale > 0 ? widget.scale : 256;
		if (widget.kind == "button") {
			const auto animation = button_scales_.find(widget.id);
			if (animation != button_scales_.end()) {
				scale = animation->second;
			}
		}
		if (widget.action.rfind("select_mode:", 0) == 0 ||
			(!game_mode_rows_.empty() && IsBaseGameModeAction(widget.action))) {
			const auto animated = game_mode_scales_.find(widget.id);
			if (animated != game_mode_scales_.end()) {
				scale = animated->second;
			} else {
				scale = (!game_mode_focus_.empty() && widget.id == game_mode_focus_) ? 256
																					 : I_UNSELECT_SCALE;
			}
		}
		const int alt_space = widget.space >= 0 ? widget.space : 5;
		const int alt_width = widget.alt_label.empty()
								  ? 0
								  : iStrLen(
										reinterpret_cast<unsigned char *>(
											const_cast<char *>(widget.alt_label.c_str())
										),
										font,
										alt_space
									);
		out << "widget=" << widget.id << ',' << widget.kind << ',' << widget.x << ',' << widget.y
			<< ',' << widget.w << ',' << widget.h << ',' << widget.label << ',' << widget.action
			<< ",font=" << font << ",width=" << width << ",scale=" << scale;
		if (widget.kind == "button") {
			const auto dissolve = button_smooth_.find(widget.id);
			out << ",smooth=" << (dissolve != button_smooth_.end() ? dissolve->second : 0);
		}
		if (alt_width > 0) {
			out << ",alt_width=" << alt_width;
		}
		if (widget.kind == "key") {
			out << ",control=" << widget.control << ",slot=" << widget.control_slot;
		}
		if (!widget.file.empty()) {
			out << ",file=" << widget.file;
		}
		if (widget.kind == "slider") {
			const bool music = widget.id == "music_volume";
			const int maximum = widget.max_value > 0 ? widget.max_value : 26;
			const int value = std::min(
				maximum, std::max(0, iGetOptionValue(music ? iMUSIC_VOLUME_CUR : iSOUND_VOLUME_CUR))
			);
			out << ",value=" << value << ",max=" << maximum;
		}
		if (!widget.native_object.empty()) {
			int native_scale = 0;
			int native_smooth = 0;
			if (NativeWidgetState(widget, &native_scale, &native_smooth)) {
				out << ",native=" << native_scale << ",native_smooth=" << native_smooth;
			}
		}
		out << '\n';
	}
	for (const auto &state : legacy_widgets_) {
		if (state->reader) {
			out << "reader=" << state->id << ",text=" << state->text_index
				<< ",page=" << state->page << ",lines=" << state->lines.size() << '\n';
		}
	}
	if (vangers::legacy::iscreen_dispatcher() != nullptr && vangers::legacy::iscreen_dispatcher()->ObjHeap != nullptr) {
		iScreenObject *object = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->ObjHeap->last;
		while (object != nullptr) {
			if (!decorations_loaded_ && object->ID_ptr.rfind("Bug", 0) == 0) {
				out << "global=" << object->ID_ptr << ',' << object->PosX << ',' << object->PosY
					<< ",scale=" << object->curHeightScale << ",smooth=" << object->SmoothLevel
					<< '\n';
			}
			object = (iScreenObject *)object->prev;
		}
	}
	if (decorations_loaded_) {
		for (auto state = legacy_widgets_.rbegin(); state != legacy_widgets_.rend(); ++state) {
			if ((*state)->text || (*state)->object == nullptr ||
				(*state)->id.rfind("Bug", 0) != 0) {
				continue;
			}
			const iScreenObject *object = (*state)->object.get();
			out << "global=" << (*state)->id << ',' << object->PosX << ',' << object->PosY
				<< ",scale=" << object->curHeightScale << ",smooth=" << object->SmoothLevel << '\n';
		}
	}
	for (std::size_t index = 0; index < slots_.size(); ++index) {
		out << "slot=" << index << ',' << (slots_[index].present ? 1 : 0) << ','
			<< slots_[index].label << ',' << slots_[index].time << '\n';
	}
	return out.str();
}

bool LayoutUiRenderer::Quant(std::string *command, std::string *error) {
	if (!active_) {
		return false;
	}
	PollInput();
	Render();
	if (pending_command_.empty()) {
		return false;
	}
	if (command != nullptr) {
		*command = pending_command_;
	}
	pending_command_.clear();
	(void)error;
	return true;
}

} // namespace vangers::ui
