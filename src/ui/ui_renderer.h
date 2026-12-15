#ifndef VANGERS_UI_UI_RENDERER_H
#define VANGERS_UI_UI_RENDERER_H

#include "script/ui_model.h"

#include <array>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct iScreen;
struct iScreenObject;
struct aciScreen;
struct aciScreenObject;
struct aButton;
struct invMatrix;
struct CounterPanel;
struct InfoPanel;
struct fncMenu;
struct fncMenuSet;
struct aciPromptData;
struct aIndData;

namespace vangers::ui {

struct UiSaveSlot {
	bool present = false;
	std::string label;
	std::string time;
};

// One dynamically injected row of the game-mode select page. Base modes stay
// on their native rows; mod modes are appended by name/title from the content
// registry, so no fixed mode count is compiled in.
struct LayoutGameModeRow {
	std::string name;
	std::string title;
};

// C++ widget renderer for the Lua/TOML screens. Lua owns the layout model,
// text catalog and named-action validation; this class owns pixels, focus,
// mouse/keyboard input and the mapping from named actions to game options.
class LayoutUiRenderer {
  public:
	LayoutUiRenderer();
	~LayoutUiRenderer();

	// Starts the main menu through the live Lua session. Returns false when
	// scripting/UI modules are unavailable; the caller then keeps the legacy
	// menu without changing game state.
	bool Start(std::string *error = nullptr);
	// Starts the in-game escave chrome over the already drawn location map.
	// The legacy buttons keep their event/animation code; the layout owns the
	// structure, named actions and hit boxes. Menu pages pass
	// `draw_global_objects` so the main-menu decorations stay visible while the
	// native page keeps drawing its own content. `native_page` switches a
	// converted row-map page to layout-owned text drawing while the native
	// iScreen keeps running its selection/press events.
	bool StartEscave(
		std::string_view screen_name,
		std::string *error = nullptr,
		bool draw_global_objects = false,
		bool native_page = false
	);
	// Replaces the mod-mode rows on the "Select Game" page. Called from the
	// native-page tick; repeated calls with the same list are no-ops so paging
	// and focus survive.
	void SetGameModeRows(std::vector<LayoutGameModeRow> rows);
	// Selects the escave location (0..6) whose geometry/art variants the next
	// StartEscave applies. Called with the live `curLocData->ID`.
	void SetLocation(int location) noexcept {
		location_ = location;
	}
	// Starts the ActInt pause overlay through the `pause` layout. The native
	// ACS objects keep drawing; the layout owns hit boxes and named actions.
	bool StartPause(std::string *error = nullptr);
	bool PauseActive() const noexcept {
		return active_ && pause_mode_;
	}
	// Starts the in-game save overlay through the `save`, `save_scr01` or
	// `save_scr02` layout, selected by the current ACS screen id. The native
	// slot-name/input helpers and save file IO keep running.
	bool StartSave(std::string *error = nullptr);
	bool SaveActive() const noexcept {
		return active_ && save_mode_;
	}
	bool QuantSave(std::string *command);
	void SaveKeyForTest(int scancode);
	void SaveClickForTest(int x, int y);
	void SaveActivateForTest(std::string_view action);
	void SaveTextForTest(std::string_view text);
	// Starts the in-game ActInt inventory overlay through the `inventory`
	// layout. ActInt keeps drawing its native background/matrix/panels; the
	// layout owns the interactive structure and named actions.
	bool StartInventory(std::string *error = nullptr);
	bool InventoryActive() const noexcept {
		return active_ && inventory_mode_;
	}
	// Validates a pending inventory click against the layout before the native
	// ActInt KeyQuant consumes the same mouse flags. Does not draw.
	void QuantInventory();
	void InventoryActivateForTest(std::string_view id);
	void InventoryClickForTest(int x, int y);
	// Binds the ActInt shop overlay (owned matrix, shop list menus, Price/Info
	// panels and the Avi00 hit box) to a layout while the native dispatcher
	// keeps drawing it.
	bool StartShopActInt(std::string *error = nullptr);
	bool ShopActIntActive() const noexcept {
		return active_ && shop_actint_mode_;
	}
	void QuantShopActInt();
	// Binds the escave dialog overlay (native answer InfoPanel and qMenu) to a
	// layout while ActInt keeps drawing the phrase and the menu rows.
	bool StartDialogActInt(std::string *error = nullptr);
	bool DialogActIntActive() const noexcept {
		return active_ && dialog_actint_mode_;
	}
	void QuantDialogActInt();
	// Binds the native AI/world-message prompt block. ActInt keeps drawing the
	// text and running its line timer.
	bool StartWorldMessage(std::string *error = nullptr);
	bool WorldMessageActive() const noexcept {
		return active_ && world_message_mode_;
	}
	void QuantWorldMessage();
	// Binds the in-game surface HUD (indicators, menus, buttons, counters,
	// InfoPanels and the IBS backdrop). The function-menu draw implementation
	// is renderer-owned; ActInt still calls it from the native menu objects.
	bool StartHud(std::string *error = nullptr);
	bool HudActive() const noexcept {
		return active_ && hud_mode_;
	}
	void QuantHud();
	// Deterministic dump of the layout-owned function-menu model, used by the
	// live HUD golden alongside the native menu dump.
	std::string HudMenusForTest() const;
	// Binds the multiplayer results page ("MultiGame Results screen" or
	// "... screen 2"). The layout draws the live row/title/back text at rest;
	// the native iscreen keeps running the row/back events.
	bool StartResults(std::string_view screen_name, std::string *error = nullptr);
	bool ResultsActive() const noexcept {
		return active_ && results_mode_;
	}
	void QuantResults(iScreen *current);
	// Renders one pause frame and consumes its input. Returns true when the
	// screen is finished; `command` is "resume" or "abort".
	bool QuantPause(std::string *command);
	bool EscaveActive() const noexcept {
		return active_ && escave_mode_;
	}
	void QuantEscave();
	// Called from iKeyTrap for the escave screen. Returns true when the layout
	// consumed the mouse event, so the legacy screen must not run it twice.
	bool HandleLiveInput(int code, int x, int y);
	void Stop();
	bool Active() const noexcept {
		return active_;
	}

	// Draws the current screen and consumes input. Returns true when a session
	// command is ready ("new_game", "load" or "quit").
	bool Quant(std::string *command, std::string *error = nullptr);

	int LoadSlot() const noexcept {
		return load_slot_;
	}
	const std::string &Status() const noexcept {
		return status_;
	}

	// Deterministic hooks for the live UI harness (TEST-13). They bypass OS
	// input and screenshots so scenarios do not depend on window focus/DPI.
	bool ActivateForTest(
		std::string_view action,
		const script::UiActionPayload &payload,
		std::string *command,
		std::string *error
	);
	void FocusForTest(int delta);
	void HoverForTest(int x, int y);
	void ClickForTest(int x, int y);
	void RightClickForTest(int x, int y);
	void KeyForTest(int scancode);
	void FrameForTest();
	void SetTestMode(bool enabled);
	std::string DumpForTest() const;
	void PauseKeyForTest(int scancode);
	void PauseClickForTest(int x, int y);
	void PauseActivateForTest(std::string_view id);
	void PauseSetScrollerForTest(std::string_view id, int value);

  private:
	struct SliderState;
	struct LegacyWidgetState;

	bool LoadScreen(std::string_view name, std::string *error);
	bool HandleInventoryClick(int x, int y);
	bool ValidateHudMenus(std::string *error);
	void LoadSliders();
	void BuildLegacyWidgets();
	bool EnsureMenuDecorations(std::string *error);
	void MergeMenuDecorations();
	const script::UiWidgetModel *DecorationAt(int x, int y) const;
	void DrawGlobalObjects();
	void DrawMenuDecorationImages();
	void DrawLegacyImages();
	void DrawLegacyText();
	void StartLegacyAnimation(const script::UiWidgetModel &widget, bool smooth_only = false);
	void ActivateImage(std::string_view id);
	bool AdvanceTextReader(int delta);
	bool LoadTextReader(LegacyWidgetState &state, int text_index, int page);
	void UpdateTextReaderPage(LegacyWidgetState &state);
	void UpdateTextReaderTitle(LegacyWidgetState &state);
	void RebuildFocus();
	void RebuildGameModeWidgets();
	std::vector<std::string> BaseGameModeIds() const;
	std::vector<std::string> GameModeItemIds() const;
	void SyncNativeGameModeSelection();
	bool FocusGameModeItem(const std::string &id);
	void BeginGameModePress(const std::string &action);
	void CompleteGameModePressIfReady();
	void ActivateUnifiedGameModeAction(const std::string &action);
	void AdvanceGameModeAnimations();
	void FocusGameMode(int delta);
	void ChangeGameModePage(int delta);
	void SetFocus(std::string id);
	void FocusNext(int delta);
	void AdvanceAnimations();
	const script::UiWidgetModel *FocusedWidget() const;
	const script::UiWidgetModel *HitTest(int x, int y) const;
	void PollInput();
	void PollPauseInput();
	void PollSaveInput();
	void HandleKey(int scancode);
	void HandlePauseKey(int scancode);
	void HandleSaveKey(int scancode);
	void HandleClick(int x, int y);
	bool HandlePauseClick(int x, int y);
	bool HandleSaveClick(int x, int y);
	void BeginSaveSlot(int slot);
	void ActivatePauseScroller(const script::UiWidgetModel &widget, int x);
	void DrawPause();
	void DrawSave();
	void HandleRightClick(int x, int y);
	void Hover(int x, int y);
	void BeginKeyCapture(const script::UiWidgetModel &widget);
	void AssignCapturedKey(int scancode);
	void DeleteBinding(const script::UiWidgetModel &widget);
	void BeginPress(
		const script::UiWidgetModel &widget,
		int target,
		int step,
		bool smooth = false,
		bool already_focused = false
	);
	void RefreshKeyLabels();
	bool IsControlsMenu() const;
	bool IsControlsPage() const;
	void ActivateWidget(const script::UiWidgetModel &widget);
	void ActivateSlider(const script::UiWidgetModel &widget, int x);
	void ActivateAction(
		std::string_view action,
		const script::UiActionPayload &payload,
		bool play_sound = true
	);
	void ChangeListSelection(int delta);
	void RefreshSlots();
	void LoadDynamicLabels();
	void DecorateLabels();
	void CaptureBackground();
	void RestoreBackground();
	void Render();
	void RenderEscave();
	void DrawScreenWidgets(std::string_view only_prefix = {});
	bool NativeWidgetState(const script::UiWidgetModel &widget, int *scale, int *smooth) const;
	bool NativeWidgetText(const script::UiWidgetModel &widget, std::string *text) const;
	bool NativeWidgetTerrain(const script::UiWidgetModel &widget, int *terrain) const;
	bool NativeWidgetTextX(const script::UiWidgetModel &widget, int *x) const;
	void RenderList(const script::UiWidgetModel &widget, int x, int y, int w, int h);
	void RenderSlider(const script::UiWidgetModel &widget, int x, int y);
	int ScaleX(int value) const;
	int ScaleY(int value) const;
	int LogicalX(int value) const;
	int LogicalY(int value) const;
	int WindowX(int value) const;
	int WindowY(int value) const;
	void SetStatus(std::string message);
	void UpdatePendingCommand(std::string command);
	void PlaySelectSound();

	script::ScriptEngine *engine_ = nullptr;
	script::UiScreenModel screen_;
	std::vector<LayoutGameModeRow> game_mode_rows_;
	int game_mode_page_ = 0;
	std::string game_mode_focus_;
	std::map<std::string, int> game_mode_scales_;
	std::string game_mode_press_id_;
	std::string game_mode_press_action_;
	int game_mode_press_frames_ = 0;
	bool game_mode_press_ready_ = false;
	// The global menu Bug* objects, merged into every menu page as image
	// widgets. Empty when the renderer is not on a menu screen.
	std::vector<script::UiWidgetModel> menu_decorations_;
	bool decorations_loaded_ = false;
	std::vector<std::string> focus_order_;
	std::string focused_;
	int list_index_ = 0;
	// The legacy Loading screen defines exactly nine save slots (Slot00..08).
	std::array<UiSaveSlot, 9> slots_;
	std::string empty_slot_label_ = "Empty slot";
	std::string unnamed_save_label_ = "Unnamed save";
	std::string on_label_ = "ON";
	std::string off_label_ = "OFF";
	std::string controls_on_label_ = "ON";
	std::string controls_off_label_ = "OFF";
	std::string capture_id_;
	int capture_control_ = 0;
	int capture_slot_ = 0;
	int capture_frame_ = 0;
	bool capturing_ = false;
	std::string status_;
	std::string pending_command_;
	int load_slot_ = -1;
	int last_wheel_ = 0;
	bool active_ = false;
	bool test_mode_ = false;
	bool escave_mode_ = false;
	// The in-world shop page shares the 800 page offset with the network
	// screens, but it must keep the live ActInt frame instead of repainting the
	// map background.
	bool escave_shop_page_ = false;
	bool escave_draw_globals_ = false;
	bool native_page_ = false;
	iScreen *escave_screen_ = nullptr;
	int escave_offset_ = 0;
	int location_ = 0;
	bool pause_mode_ = false;
	aciScreen *pause_screen_ = nullptr;
	aciScreen *pause_previous_screen_ = nullptr;
	bool pause_capture_pending_ = false;
	std::map<std::string, aciScreenObject *> pause_objects_;
	int pause_active_scroller_ = 0;
	std::string pause_command_;
	bool save_mode_ = false;
	aciScreen *save_screen_ = nullptr;
	aciScreen *save_previous_screen_ = nullptr;
	bool save_capture_pending_ = false;
	std::map<std::string, aciScreenObject *> save_objects_;
	std::map<int, aciScreenObject *> save_slots_;
	std::string save_command_;
	int save_caret_timer_ = 0;
	bool inventory_mode_ = false;
	bool shop_actint_mode_ = false;
	bool dialog_actint_mode_ = false;
	bool world_message_mode_ = false;
	bool hud_mode_ = false;
	bool results_mode_ = false;
	iScreen *results_screen_ = nullptr;
	int results_offset_ = 0;
	std::map<std::string, int> button_scales_;
	std::map<std::string, int> button_smooth_;
	std::string press_id_;
	std::string press_action_;
	int press_target_ = 0;
	int press_step_ = 73;
	bool press_smooth_ = false;
	int press_rise_frames_ = 0;
	int press_smooth_frames_ = 0;
	int press_hold_frames_ = 0;
	bool press_hold_started_ = false;
	std::map<std::string, std::unique_ptr<SliderState>> sliders_;
	std::vector<std::unique_ptr<LegacyWidgetState>> legacy_widgets_;
	std::vector<unsigned char> background_heights_;
	std::vector<unsigned char> background_colors_;
	bool has_background_ = false;
};

} // namespace vangers::ui

#endif // VANGERS_UI_UI_RENDERER_H
