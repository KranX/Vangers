#ifndef VANGERS_LEGACY_STATE_H
#define VANGERS_LEGACY_STATE_H

#include "../network_session_context.h"
#include "net_rnd.h"

struct uvsVanger;

namespace vangers::legacy {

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
	NetRndType rnd;
};
struct WorldState {
	int current_world = 0;
	uvsVanger *gamer = nullptr;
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
inline unsigned &rndval() {
	return runtime().rng.rnd;
}
inline unsigned &real_rndval() {
	return runtime().rng.real_rnd;
}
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
inline NetRndType &net_rnd() {
	return runtime().network.rnd;
}

} // namespace vangers::legacy

#endif // VANGERS_LEGACY_STATE_H
