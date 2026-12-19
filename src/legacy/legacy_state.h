#ifndef VANGERS_LEGACY_STATE_H
#define VANGERS_LEGACY_STATE_H

#include "../network_session_context.h"
#include "net_rnd.h"

struct uvsVanger;
struct uvsWorld;
struct uvsGamerResult;
struct uvsContimer;
struct uvsMechosType;
struct uvsItemType;
struct uvsActInt;
struct iScreenDispatcher;
struct iScreenObject;
struct iScreenEventCommand;
struct iScreenFont;
struct HFont;
struct iListElement;
struct aciML_Dispatcher;
class XSocket;
class InputEventBuffer;
class OutputEventBuffer;
struct PlayerBody;
struct PlayerData;
struct PlayersList;
struct ServerData;
struct iScreenOption;
struct aciScreenDispatcher;
struct actIntDispatcher;
struct GameObjectDispatcher;
struct ModelDispatcher;
struct ActionDispatcher;
struct EffectDispatcher;
struct InsectList;
struct PalConstructor;
struct CompasObject;

namespace vangers::legacy {

using LayoutEscaveInputHook = bool (*)(int code, int x, int y);

// Transitional state containers. They hold existing legacy state while the
// old globals are being migrated behind narrow accessors. New code must not
// depend on this header directly.
struct AppState {
	int quit = 1;
	int dead = 0;
	int pause = 0;
	int redraw = 1;
	int first_draw = 1;
	int is_main_menu = 0;
	int game_quant_return_value = 0;
	int game_over_trigger = -1;
	int rto_game_quant_timer = 0;
	double game_time_coeff = 0.0;
	int timer_mode = 1;
};
struct NetworkState {
	int on = 0;
	int global_station = 0;
	int local_station = 0;
	int local_net_environment = 0;
	unsigned int global_time = 0;
	NetRndType rnd;
};
struct WorldState {
	int current_world = 0;
	uvsVanger *gamer = nullptr;
	uvsWorld *worlds[32] = {};
	int current_cycle = 0;
	int bunch_number = 0;
	int kron_active = 0;
	int current_world_unable = 0;
	int gamer_wait_game = 0;
	int random_world = 0;
	int unikume_mechos = 1;
	int quantity = 0;
	int network_change_world = 0;
	int game_point = 0;
	int ai_cut_luck = 0;
	int ai_cut_dominance = 0;
	int base_world_count = 10;
	uvsMechosType **mechos_table = nullptr;
	uvsItemType **item_table = nullptr;
	int max_item_type = 0;
	int max_mechos_type = 0;
	uvsActInt *g_mechos = nullptr;
	uvsActInt *g_item = nullptr;
	uvsActInt *g_gamer = nullptr;
	uvsActInt *g_gamer_mechos = nullptr;
	uvsActInt *g_treasure_item = nullptr;
};
struct CameraState {
	int view_x = 0;
	int view_y = 0;
	int view_z = 512;
	int turn_angle = 0;
	int slope_angle = 0;
	int screen_cx = 0;
	int screen_cy = 0;
	int scale_map = 256;
	int scale_map_inv = 256;
	double scale_map_flt = 1.0;
	double scale_map_inv_flt = 1.0;
	int pre_view_y = 0;
	double mi = 0.0;
	double miz = 0.0;
	double mit = 0.0;
	double mii = 0.0;
	double mis = 0.0;
	double drag = 0.0;
	double dragz = 0.0;
	double dragt = 0.0;
	double dragi = 0.0;
	double drags = 0.0;
	double vz_min = 0.0;
	double vt_min = 0.0;
	double vs_min = 0.0;
	int turn_impulse = 1 << 11;
	int zmin = 400;
	int slope_min = 0;
	int zmax = 800;
	double vmax = 20.0;
	double x = 0.0;
	double vx = 0.0;
	double y = 0.0;
	double vy = 0.0;
	double z = 0.0;
	double vz = 0.0;
	double t = 0.0;
	double vt = 0.0;
	double vi = 0.0;
	double s = 0.0;
	double vs = 0.0;
	double vibration_x = 0.0;
	double vibration_y = 0.0;
	int stop = 0;
	int moving_log = 0;
	int x_prev = 0;
	int y_prev = 0;
	int moving_xy_enable = 0;
	int moving_z_enable = 0;
	int slope_enable = 0;
	int rotate_enable = 0;
};
struct RenderState {
	int depth_show = 0;
	int advanced_view = 0;
	unsigned char **world_pal_data = nullptr;
	int world_pal_num = 0;
	int world_pal_current = 0;
	int color_show = 1;
	int skip_show = 1;
	int xside = 200;
	int yside = 170;
	int xsize = 2 * 200 + 1;
	int ysize = 2 * 170 + 1;
	unsigned char *palbuf = nullptr;
	unsigned char *palbuf_a = nullptr;
	unsigned char *palbuf_c = nullptr;
	unsigned char *palbuf_org = nullptr;
	unsigned char *palbuf_int = nullptr;
	unsigned char *palbuf_black = nullptr;
	unsigned char *palbuf_src = nullptr;
	CameraState camera;
};
struct AudioState {
	int sound_flag = 0;
	int sound_volume_cd = -1;
	int sound_volume_panning = 1;
	int music_on = 1;
	int effect_in_use = 0;
	int effect_in_use_priory = 0;
	int snd_background_max = 0;
	int snd_step_max = 0;
	int snd_scratch_max = 0;
	int engine_noise = 1;
	int background_sound = 1;
	int mute_log = 0;
	int keep_on = 0;
	int auto_run = 0;
};
struct UiState {
	int chat_on = 0;
	int chat_exit = 0;
	int chat_skip = 0;
	int chat_filter = 0;
	int chat_filter_id = 0;
	int chat_mute = 0;
	int chat_back_log = 1;
	bool chat_cursor_flag = false;
	int chat_cursor_timer = 0;
	int screen_offs = 0;
	int screen_offs_delta = 0;
	int screen_target_offs = 0;
	int screen_last_input = 0;
	int screen_chat = 0;
	int screen_active = 0;
	int first_init = 0;
	int frame_flag = 0;
	int cur_multi_game = 0;
	int ev_line_id = 0;
	int cur_hall = 0;
	int bounds_log = 0;
	int abort_game_flag = 0;
	int abort_game_mode = 1;
	int act_int_log = 0;
	int credits[8] = {};
	int cur_energy = 63;
	int max_energy = 64;
	int cur_armor = 63;
	int max_armor = 64;
	int pickup_items = 1;
	int pickup_devices = 1;
	int cur_luck = 0;
	int prev_luck = -1;
	int cur_dominance = 0;
	int prev_dominance = -1;
	int text_end_flag = 0;
	int cur_dvc_resource = 0;
	int max_dvc_resource = 1;
	int cur_jump_count = 3;
	int max_jump_count = 5;
	int prev_jump_count = -1;
	int cur_jump_impulse = 0;
	int max_jump_impulse = 1;
	int second_matrix_id = 0;
	int cur_mechos_id = 0;
	int racing_flag = 0;
	int keyboard_locked = 0;
	int mouse_l_flag = 0;
	int mouse_r_flag = 0;
	int os_id = 0;
	int cell_size = 20;
	int iscreen_cell_size = 20;
	int saved_cell_size = 20;
	unsigned char *cell_frame = nullptr;
	int num_color_schemes = 0;
	int color_scheme_len = 0;
	unsigned char **color_schemes = nullptr;
	unsigned char *cur_color_scheme = nullptr;
	unsigned char *act_int_pal = nullptr;
	aciML_Dispatcher *ml_dispatcher = nullptr;
	char *cur_race_type = nullptr;
	char *cur_race_info = nullptr;
	int gamer_color = 0;
	const char *cur_location_name = "";
	int game_over_id = 0;
	char *game_over_text = nullptr;
	iListElement *shop_item = nullptr;
	const char *video_path = "resource/video/";
	const char *video_path_default = "resource/video/";
	HFont **hfont_table = nullptr;
	int num_fonts = 1;
	iScreenFont **iscreen_font_table = nullptr;
	iScreenEventCommand *current_event_command = nullptr;
	int event_flag = 0;
	LayoutEscaveInputHook layout_escave_input_hook = nullptr;
	iScreenOption **screen_options = nullptr;
	iScreenDispatcher *iscreen_dispatcher = nullptr;
	iScreenObject *moved_object = nullptr;
	aciScreenDispatcher *screen_dispatcher = nullptr;
	actIntDispatcher *act_int_dispatcher = nullptr;
};
struct InputState {
	int mouse_x = 0;
	int mouse_y = 0;
	int mouse_prev_x = 0;
	int mouse_prev_y = 0;
	short mouse_size_x = 0;
	short mouse_size_y = 0;
	short mouse_size = 0;
	unsigned char *mouse_frames = nullptr;
	int mouse_l_press_flag = 0;
	int mouse_r_press_flag = 0;
};
struct Dispatchers {};
struct RngState {
	unsigned rnd = 83;
	unsigned real_rnd = 83;
};

struct LegacyRuntime {
	AppState app;
	NetworkState network;
	WorldState world;
	RenderState render;
	AudioState audio;
	UiState ui;
	InputState input;
	Dispatchers dispatchers;
	RngState rng;
	// Not part of NetworkState: the replicated object store is an injected
	// dependency, not a legacy global.
	vangers::network::NetworkSessionContext network_session;
};

LegacyRuntime &runtime();

// Narrow accessors for migrated legacy application state.
inline int &quit() {
	return runtime().app.quit;
}
inline int &dead() {
	return runtime().app.dead;
}
inline int &pause() {
	return runtime().app.pause;
}
inline int &redraw() {
	return runtime().app.redraw;
}
inline int &first_draw() {
	return runtime().app.first_draw;
}
inline int &is_main_menu() {
	return runtime().app.is_main_menu;
}
inline int &game_quant_return_value() {
	return runtime().app.game_quant_return_value;
}
inline int &game_over_trigger() {
	return runtime().app.game_over_trigger;
}
inline int &rto_game_quant_timer() {
	return runtime().app.rto_game_quant_timer;
}
inline double &game_time_coeff() {
	return runtime().app.game_time_coeff;
}
inline int &timer_mode() {
	return runtime().app.timer_mode;
}

// Narrow accessor for the current legacy world id.
inline int &current_world() {
	return runtime().world.current_world;
}
inline uvsVanger *&gamer() {
	return runtime().world.gamer;
}
inline int &current_cycle() {
	return runtime().world.current_cycle;
}
inline int &bunch_number() {
	return runtime().world.bunch_number;
}
inline int &kron_active() {
	return runtime().world.kron_active;
}
inline int &current_world_unable() {
	return runtime().world.current_world_unable;
}
inline int &gamer_wait_game() {
	return runtime().world.gamer_wait_game;
}
inline int &random_world() {
	return runtime().world.random_world;
}
inline int &unikume_mechos() {
	return runtime().world.unikume_mechos;
}
inline int &quantity() {
	return runtime().world.quantity;
}
inline int &network_change_world() {
	return runtime().world.network_change_world;
}
inline int &game_point() {
	return runtime().world.game_point;
}
inline int &ai_cut_luck() {
	return runtime().world.ai_cut_luck;
}
inline int &ai_cut_dominance() {
	return runtime().world.ai_cut_dominance;
}
inline int &base_world_count() {
	return runtime().world.base_world_count;
}
inline uvsMechosType **&mechos_table() {
	return runtime().world.mechos_table;
}
inline uvsItemType **&item_table() {
	return runtime().world.item_table;
}
inline int &max_item_type() {
	return runtime().world.max_item_type;
}
inline int &max_mechos_type() {
	return runtime().world.max_mechos_type;
}
inline uvsActInt *&g_mechos() {
	return runtime().world.g_mechos;
}
inline uvsActInt *&g_item() {
	return runtime().world.g_item;
}
inline uvsActInt *&g_gamer() {
	return runtime().world.g_gamer;
}
inline uvsActInt *&g_gamer_mechos() {
	return runtime().world.g_gamer_mechos;
}
inline uvsActInt *&g_treasure_item() {
	return runtime().world.g_treasure_item;
}
inline unsigned &rndval() {
	return runtime().rng.rnd;
}
inline unsigned &real_rndval() {
	return runtime().rng.real_rnd;
}
inline uvsWorld **world_table() {
	return runtime().world.worlds;
}
uvsGamerResult &gamer_result();
uvsContimer &con_timer();
GameObjectDispatcher &game_dispatcher();
ModelDispatcher &model_dispatcher();
ActionDispatcher &action_dispatcher();
EffectDispatcher &effect_dispatcher();
InsectList &insect_dispatcher();
PalConstructor &pal_constructor();
CompasObject &compas_object();
XSocket &main_socket();
InputEventBuffer &events_in();
OutputEventBuffer &events_out();
PlayerBody &my_player_body();
PlayerData *&my_player_data();
PlayersList &players_list();
ServerData &my_server_data();
int (&object_id_offsets())[16];
int &stuff_id_offsets();
inline int &depth_show() {
	return runtime().render.depth_show;
}
inline int &advanced_view() {
	return runtime().render.advanced_view;
}
inline unsigned char **&world_pal_data() {
	return runtime().render.world_pal_data;
}
inline int &world_pal_num() {
	return runtime().render.world_pal_num;
}
inline int &world_pal_current() {
	return runtime().render.world_pal_current;
}
inline int &color_show() {
	return runtime().render.color_show;
}
inline int &skip_show() {
	return runtime().render.skip_show;
}
inline int &xside() {
	return runtime().render.xside;
}
inline int &yside() {
	return runtime().render.yside;
}
inline int &xsize() {
	return runtime().render.xsize;
}
inline int &ysize() {
	return runtime().render.ysize;
}
inline CameraState &camera() {
	return runtime().render.camera;
}
inline unsigned char *&palbuf() {
	return runtime().render.palbuf;
}
inline unsigned char *&palbuf_a() {
	return runtime().render.palbuf_a;
}
inline unsigned char *&palbuf_c() {
	return runtime().render.palbuf_c;
}
inline unsigned char *&palbuf_org() {
	return runtime().render.palbuf_org;
}
inline unsigned char *&palbuf_int() {
	return runtime().render.palbuf_int;
}
inline unsigned char *&palbuf_black() {
	return runtime().render.palbuf_black;
}
inline unsigned char *&palbuf_src() {
	return runtime().render.palbuf_src;
}
inline int &sound_flag() {
	return runtime().audio.sound_flag;
}
inline int &sound_volume_cd() {
	return runtime().audio.sound_volume_cd;
}
inline int &sound_volume_panning() {
	return runtime().audio.sound_volume_panning;
}
inline int &music_on() {
	return runtime().audio.music_on;
}
inline int &effect_in_use() {
	return runtime().audio.effect_in_use;
}
inline int &effect_in_use_priory() {
	return runtime().audio.effect_in_use_priory;
}
inline int &snd_background_max() {
	return runtime().audio.snd_background_max;
}
inline int &snd_step_max() {
	return runtime().audio.snd_step_max;
}
inline int &snd_scratch_max() {
	return runtime().audio.snd_scratch_max;
}
inline int &engine_noise() {
	return runtime().audio.engine_noise;
}
inline int &background_sound() {
	return runtime().audio.background_sound;
}
inline int &mute_log() {
	return runtime().audio.mute_log;
}
inline int &keep_on() {
	return runtime().audio.keep_on;
}
inline int &auto_run() {
	return runtime().audio.auto_run;
}
inline int &chat_on() {
	return runtime().ui.chat_on;
}
inline int &chat_exit() {
	return runtime().ui.chat_exit;
}
inline int &chat_skip() {
	return runtime().ui.chat_skip;
}
inline int &chat_filter() {
	return runtime().ui.chat_filter;
}
inline int &chat_filter_id() {
	return runtime().ui.chat_filter_id;
}
inline int &chat_mute() {
	return runtime().ui.chat_mute;
}
inline int &chat_back_log() {
	return runtime().ui.chat_back_log;
}
inline bool &chat_cursor_flag() {
	return runtime().ui.chat_cursor_flag;
}
inline int &chat_cursor_timer() {
	return runtime().ui.chat_cursor_timer;
}
inline int &screen_offs() {
	return runtime().ui.screen_offs;
}
inline int &screen_offs_delta() {
	return runtime().ui.screen_offs_delta;
}
inline int &screen_target_offs() {
	return runtime().ui.screen_target_offs;
}
inline int &screen_last_input() {
	return runtime().ui.screen_last_input;
}
inline int &screen_chat() {
	return runtime().ui.screen_chat;
}
inline int &screen_active() {
	return runtime().ui.screen_active;
}
inline int &first_init() {
	return runtime().ui.first_init;
}
inline int &frame_flag() {
	return runtime().ui.frame_flag;
}
inline int &cur_multi_game() {
	return runtime().ui.cur_multi_game;
}
inline int &ev_line_id() {
	return runtime().ui.ev_line_id;
}
inline int &cur_hall() {
	return runtime().ui.cur_hall;
}
inline int &bounds_log() {
	return runtime().ui.bounds_log;
}
inline int &abort_game_flag() {
	return runtime().ui.abort_game_flag;
}
inline int &abort_game_mode() {
	return runtime().ui.abort_game_mode;
}
inline int &act_int_log() {
	return runtime().ui.act_int_log;
}
inline int (&credits())[8] {
	return runtime().ui.credits;
}
inline int &cur_energy() {
	return runtime().ui.cur_energy;
}
inline int &max_energy() {
	return runtime().ui.max_energy;
}
inline int &cur_armor() {
	return runtime().ui.cur_armor;
}
inline int &max_armor() {
	return runtime().ui.max_armor;
}
inline int &pickup_items() {
	return runtime().ui.pickup_items;
}
inline int &pickup_devices() {
	return runtime().ui.pickup_devices;
}
inline int &cur_luck() {
	return runtime().ui.cur_luck;
}
inline int &prev_luck() {
	return runtime().ui.prev_luck;
}
inline int &cur_dominance() {
	return runtime().ui.cur_dominance;
}
inline int &prev_dominance() {
	return runtime().ui.prev_dominance;
}
inline int &text_end_flag() {
	return runtime().ui.text_end_flag;
}
inline int &cur_dvc_resource() {
	return runtime().ui.cur_dvc_resource;
}
inline int &max_dvc_resource() {
	return runtime().ui.max_dvc_resource;
}
inline int &cur_jump_count() {
	return runtime().ui.cur_jump_count;
}
inline int &max_jump_count() {
	return runtime().ui.max_jump_count;
}
inline int &prev_jump_count() {
	return runtime().ui.prev_jump_count;
}
inline int &cur_jump_impulse() {
	return runtime().ui.cur_jump_impulse;
}
inline int &max_jump_impulse() {
	return runtime().ui.max_jump_impulse;
}
inline int &second_matrix_id() {
	return runtime().ui.second_matrix_id;
}
inline int &cur_mechos_id() {
	return runtime().ui.cur_mechos_id;
}
inline int &keyboard_locked() {
	return runtime().ui.keyboard_locked;
}
inline int &mouse_l_flag() {
	return runtime().ui.mouse_l_flag;
}
inline int &mouse_r_flag() {
	return runtime().ui.mouse_r_flag;
}
inline int &os_id() {
	return runtime().ui.os_id;
}
inline int &cell_size() {
	return runtime().ui.cell_size;
}
inline int &iscreen_cell_size() {
	return runtime().ui.iscreen_cell_size;
}
inline int &saved_cell_size() {
	return runtime().ui.saved_cell_size;
}
inline unsigned char *&cell_frame() {
	return runtime().ui.cell_frame;
}
inline int &num_color_schemes() {
	return runtime().ui.num_color_schemes;
}
inline int &color_scheme_len() {
	return runtime().ui.color_scheme_len;
}
inline unsigned char **&color_schemes() {
	return runtime().ui.color_schemes;
}
inline unsigned char *&cur_color_scheme() {
	return runtime().ui.cur_color_scheme;
}
inline unsigned char *&act_int_pal() {
	return runtime().ui.act_int_pal;
}
inline aciML_Dispatcher *&ml_dispatcher() {
	return runtime().ui.ml_dispatcher;
}
inline int &racing_flag() {
	return runtime().ui.racing_flag;
}
inline char *&cur_race_type() {
	return runtime().ui.cur_race_type;
}
inline char *&cur_race_info() {
	return runtime().ui.cur_race_info;
}
inline int &gamer_color() {
	return runtime().ui.gamer_color;
}
inline const char *&cur_location_name() {
	return runtime().ui.cur_location_name;
}
inline int &game_over_id() {
	return runtime().ui.game_over_id;
}
inline char *&game_over_text() {
	return runtime().ui.game_over_text;
}
inline iListElement *&shop_item() {
	return runtime().ui.shop_item;
}
inline const char *&video_path() {
	return runtime().ui.video_path;
}
inline const char *&video_path_default() {
	return runtime().ui.video_path_default;
}
inline HFont **&hfont_table() {
	return runtime().ui.hfont_table;
}
inline int &num_fonts() {
	return runtime().ui.num_fonts;
}
inline iScreenFont **&iscreen_font_table() {
	return runtime().ui.iscreen_font_table;
}
inline iScreenEventCommand *&current_event_command() {
	return runtime().ui.current_event_command;
}
inline int &event_flag() {
	return runtime().ui.event_flag;
}
inline LayoutEscaveInputHook &layout_escave_input_hook() {
	return runtime().ui.layout_escave_input_hook;
}
inline iScreenOption **&screen_options() {
	return runtime().ui.screen_options;
}
inline iScreenDispatcher *&iscreen_dispatcher() {
	return runtime().ui.iscreen_dispatcher;
}
inline iScreenObject *&moved_object() {
	return runtime().ui.moved_object;
}
inline aciScreenDispatcher *&screen_dispatcher() {
	return runtime().ui.screen_dispatcher;
}
inline actIntDispatcher *&act_int_dispatcher() {
	return runtime().ui.act_int_dispatcher;
}
inline int &mouse_x() {
	return runtime().input.mouse_x;
}
inline int &mouse_y() {
	return runtime().input.mouse_y;
}
inline int &mouse_prev_x() {
	return runtime().input.mouse_prev_x;
}
inline int &mouse_prev_y() {
	return runtime().input.mouse_prev_y;
}
inline short &mouse_size_x() {
	return runtime().input.mouse_size_x;
}
inline short &mouse_size_y() {
	return runtime().input.mouse_size_y;
}
inline short &mouse_size() {
	return runtime().input.mouse_size;
}
inline unsigned char *&mouse_frames() {
	return runtime().input.mouse_frames;
}
inline int &mouse_l_press_flag() {
	return runtime().input.mouse_l_press_flag;
}
inline int &mouse_r_press_flag() {
	return runtime().input.mouse_r_press_flag;
}

// Narrow accessors for migrated legacy network flags. They are temporary until
// the remaining direct users are moved behind the network facade.
inline int &network_on() {
	return runtime().network.on;
}
inline int &global_station() {
	return runtime().network.global_station;
}
inline int &local_station() {
	return runtime().network.local_station;
}
inline int &local_net_environment() {
	return runtime().network.local_net_environment;
}
inline unsigned int &net_global_time() {
	return runtime().network.global_time;
}
inline NetRndType &net_rnd() {
	return runtime().network.rnd;
}

} // namespace vangers::legacy

#endif // VANGERS_LEGACY_STATE_H
