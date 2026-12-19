#ifndef __NETWORK_H__
#define __NETWORK_H__
#include "xglobal.h"

#include "zmod_client.h"

#include "multiplayer.h"
#include "xcontainers.h"
#include "xsocket.h"
#include "legacy/legacy_state.h"

namespace vangers::network {
class NetworkObjectStore;
struct NetworkSessionContext;
}

#define DEFAULT_SERVER_PORT 2197

extern double zMod_cycle;
extern double zMod_flood_level_delta;

/*****************************************************************
			Механизм поиска сереров
*****************************************************************/
struct ServerFindChain {
	char *domain_name;
	int IP;
	int port;
	int game_ID;
	int configured;
	char name[128];
	ServerData data;
	ServerFindChain *next;
	ServerFindChain *prev;
	XTList<ServerFindChain> *list;

	ServerFindChain(
		int IP = 0,
		int port = 0,
		char *domain_name = 0,
		int game_ID = 0,
		char *game_name = 0
	);
	~ServerFindChain();
	void connect(XSocket &target);
};

struct ServersList: XTList<ServerFindChain> {
	char domain_name[257];

	void clear_states();
	int talk_to_server(int IP, int port, char *domain_name, int only_new_game = 0);
	int find_servers_in_the_internet(char *host_name, int host_port = DEFAULT_SERVER_PORT);
};

/*******************************************************************************
			Players manipulation tools
*******************************************************************************/
const int MAX_ACTIVE_SLOT = 8;
struct PlayerData {
	int client_ID;
	int x, y;
	int world;
	char *name;
	int status;
	int GamingFlag;
	PlayerData *next;
	PlayerData *prev;
	XTList<PlayerData> *list;

	int CreatePlayerFlag;
	int LastDestroyedNetID;
	void *uvsPoint;

	int SlotNetID[MAX_ACTIVE_SLOT];
	int SlotStuffNetID[MAX_ACTIVE_SLOT];
	int SlotFireCount[MAX_ACTIVE_SLOT];

	PlayerBody body;

	PlayerData(int client_id);
	~PlayerData() {
		if (name)
			delete[] name;
	}
};

class InputEventBuffer;

struct PlayersList: XTList<PlayerData> {
	int NumGamingPeople;

	PlayersList() {
		NumGamingPeople = 0;
	}

	PlayerData *find_any(int client_id);
	PlayerData *find(int client_id);
	void single_parsing(int event_ID);
	void reset_states();
	void delete_old_players();
	void parsing_names_query();
	void parsing_total_body_query(
		InputEventBuffer &events,
		int global_station_id,
		PlayerData *&my_player
	);
	void merge_total_body_query();
	unsigned int get_team_mask(int color);
};

/*******************************************************************************
			Chat Tool
*******************************************************************************/
// send message modes
enum { MESSAGE_FOR_ALL, MESSAGE_FOR_TEAM, MESSAGE_FOR_PLAYER };

// teams...
enum {
	TEAM_GREEN,
	TEAM_ORANGE,
	TEAM_BLUE,
	TEAM_YELLOW,
	TEAM_RED,
	TEAM_WHITE,
	TEAM_GRAY,
	TEAM_BLACK,
	TEAM_CAMOUFLAGE,
	TEAM_PATROL
};

struct MessageElement: XListElement {
	char *message;
	int color;
	Uint64 time; // zmod
	MessageElement(const char *player_name, char *msg, int color = 0);
	~MessageElement() {
		delete[] message;
	}
};

struct MessageDispatcher: XList {
	int max_number_of_messages;
	int new_messages; // zmod
	MessageDispatcher(int max_num_messages = 100): XList() {
		max_number_of_messages = max_num_messages;
	}
	MessageElement *first() {
		return (MessageElement *)fPtr;
	}
	MessageElement *last() {
		return (MessageElement *)lPtr;
	}
	void send(char *message, int mode, int parameter);
	void receive();
};

/*******************************************************************************
			Top List
*******************************************************************************/
struct RatingData {
	char *name;
	float rating;

	RatingData(char *_name, float rating);
	~RatingData();

	RatingData *next;
	RatingData *prev;
	XTList<RatingData> *list;
};

struct TopList: XTList<RatingData> {
	TopList(int MP_game);
	~TopList();
};

/*******************************************************************************
			Events Dispatchers
*******************************************************************************/
extern XSocket main_socket;

class OutputEventBuffer: public XBuffer {
	short n_event;
	int pointer_to_the_first_event;
	int pointer_to_the_last_event;
	int pointer_to_size_of_event;

	int full_event_size(int index);

  public:
	OutputEventBuffer(unsigned int size);
	void clear();

	void create_permanent_object(int ID, int x, int y, int radius, int flags = 0);
	void update_object(int ID, int x, int y, int flags = 0);
	void delete_object(int ID);
	void begin_item_transfer(
		int transfer_type,
		int oldID,
		int newID,
		int x,
		int y,
		int radius,
		int flags = 0
	);

	void begin_create_z_object(int Type, int ID);

	void begin_server_data();
	void begin_direct_send(unsigned int mask);
	void begin_event(int event_ID);

	void end_body();

	void register_name(char *name, char *password);
	void set_world(int world, int y_size_of_world);
	void set_position(int x, int y, int y_half_size_of_screen);
	void set_player_body(PlayerBody &body);

	int number_of_events() {
		return n_event;
	}
	int send(int system_send = 0, XSocket &sock = main_socket);	   // returns number of sent bytes
	int send_simple_query(int event, XSocket &sock = main_socket); // Sends one-byte events
	int send_simple_query(
		int event,
		unsigned char data,
		XSocket &sock = main_socket
	); // Sends two-byte events
	int send_simple_query(
		int event,
		unsigned char data1,
		unsigned char data2,
		XSocket &sock = main_socket
	); // Sends three-byte events
};

class InputEventBuffer: public XBuffer {
	unsigned char event_ID, client_ID, world;
	unsigned char item_state;
	unsigned char item_removed_reason;
	unsigned short event_size, body_size;
	unsigned short x, y, radius;
	int time, object_ID;
	int item_previous_ID;
	int item_removed_paired_ID;

	unsigned int next_event_pointer;
	unsigned int filled_size;
	vangers::network::NetworkObjectStore *object_store_ = nullptr;

  public:
	InputEventBuffer(unsigned int size);
	void reset();
	void BindObjectStore(vangers::network::NetworkObjectStore *store) {
		object_store_ = store;
	}

	int receive(
		XSocket &sock = main_socket,
		int dont_free = 0
	); // 0 if there isn't any enents,  first EventID othewise
	int receive_waiting_for_event(
		int event,
		XSocket &sock = main_socket,
		int skip_if_aint = 0
	); // Waits for event for a waiting_delay and moves it ot the begining of buffer. All others
	   // events will be saved

	int current_event() {
		return event_ID;
	} // 0 if there isn't any enents,  EventID othewise
	int current_ID() {
		return object_ID;
	}
	int current_creator() {
		return client_ID;
	}
	int current_time() {
		return time;
	}
	int current_x() {
		return x;
	}
	int current_y() {
		return y;
	}
	int current_radius() {
		return radius;
	}
	int current_body_size() {
		return body_size;
	}
	int current_item_state() {
		return item_state;
	}
	int current_item_previous_ID() {
		return item_previous_ID;
	}
	int current_item_removed_paired_ID() {
		return item_removed_paired_ID;
	}
	int current_item_removed_reason() {
		return item_removed_reason;
	}
	// 1. If there isn't such a datum in the event (x,y for delete_object), no error will be
	// generated
	// 2. To read body use > or read() of XBuffer.
	void ignore_event(); // Skip body, if any
	int next_event();	 // 0 if there isn't any enents,  EventID othewise

	int get_byte() {
		unsigned char t;
		*this > t;
		return (int)t;
	}
	int get_short() {
		short t;
		*this > t;
		return (int)t;
	}
	double get_float() {
		float t;
		*this > t;
		return (double)t;
	}
	int get_word() {
		unsigned short t;
		*this > t;
		return (int)t;
	}
	int get_int() {
		int t;
		*this > t;
		return (int)t;
	}
	unsigned int get_dword() {
		unsigned int t;
		*this > t;
		return (unsigned int)t;
	}
	int parsing_names_query();
	int parsing_coords_query();
	int parsing_players_data_query();
};

/*****************************************************************
				Prototypes
*****************************************************************/
namespace KDWIN {
int create_server(int port);
void destroy_server();
} // namespace KDWIN

int connect_to_server(
	ServerFindChain *p,
	vangers::network::NetworkSessionContext &session
);

namespace vangers::script {
struct GameModeView;
}

// Selects a mod-declared game mode (for example "example:snake") for games
// created by this client. An empty name restores the legacy mode.
void network_set_game_mode(const char *name);
const char *network_get_game_mode();
// Mod-mode relay hooks. The host creates the shared checkpoint objects; every
// client creates a private progress object and advances it in snake order.
void NetworkGameModeQuant();
int NetworkGameModeExpectedCheckpoint();
bool NetworkGameModePassCheckpoint(int checkpoint_index);
// Expected mod checkpoint for the legacy Passembloss compass. Returns 1 with
// coordinates, 0 when the chain is complete, or -1 when no mode is active.
int NetworkGameModeCompassTarget(
	int *x,
	int *y,
	int *z,
	int *order_index,
	int *order_count,
	int *world = nullptr
);
// Relays a checkpoint pass when the local vanger is inside the expected
// checkpoint object. Returns true when this call advanced the progress.
bool NetworkGameModeCheckPass(int x, int y);
// Coordinates of the checkpoint just passed by a Lua mode. Returns true once
// per pass so the world layer can place the native pass effect.
bool NetworkGameModeConsumePassPoint(int *x, int *y);
// Number of checkpoints passed in chain order, derived from the relayed
// progress record. Equals the full count after the chain is complete.
int NetworkGameModePassedCheckpointCount();
// Passed count for any station from its replicated progress object, or -1
// while that object is not available.
int NetworkGameModeCheckpointProgress(int station);
// Number of checkpoints in the active mod mode, or 0 when no mod mode is
// active. Legacy Passembloss arrays are sized from this so the compass and
// ranking code see the same chain as the relay objects.
int NetworkGameModeCheckpointCount();
// True when a mod game mode is active, independent of the legacy adapter.
bool NetworkGameModeActive();
// Optional world-enter prompt from the active mode view.
const char *NetworkGameModeStartMessage();
// View descriptor of the active mod mode, or nullptr outside a mode.
const vangers::script::GameModeView *NetworkGameModeView();
// One-shot race-finish report. Returns true on the tick the relayed chain
// completes and writes the full checkpoint count. The world layer applies the
// descriptor's finish action and message.
bool NetworkGameModePollFinish(int *passed_checkpoints);
// Returns the legacy game type a mod mode reuses (VAN_WAR..MUSTODONT), or -1.
int network_game_mode_base_game_type(const char *mode_name);
const char *network_game_mode_title(const char *mode_name);
// Applies the mode's circular spawn ring when the player unit is created.
// Returns true when x/y were replaced. Safe to call outside a modded game.
bool NetworkGameModeSpawnPoint(int *x, int *y);
int restore_connection();
void disconnect_from_server(vangers::network::NetworkSessionContext &session);
// Closes a connection left behind by a cancelled connect/configuration stage.
void network_rollback_cancelled_connection(
	const char *stage,
	vangers::network::NetworkSessionContext &session
);

bool set_time_by_server(int n_measures = 16);
int set_world(int world, int world_y_size);
void leave_world();
bool total_players_data_list_query();
void request_total_players_data_list_query_async();

void send_player_body(PlayerBody &body);

void short_network_analysis(XBuffer &out);
void network_analysis(XBuffer &out, int integral);
void delay(int msec);

// Persistent multiplayer diagnostics.  These functions are intentionally
// no-ops until a multiplayer connection opens network-client.log.
void network_log_printf(const char *tag, const char *fmt, ...);
void network_log_object_event(
	const char *direction,
	int event_ID,
	int object_ID,
	int creator,
	int time,
	int x,
	int y,
	int radius,
	int body_size,
	const char *decision = 0
);
void network_log_item_event(
	const char *tag,
	int NetID,
	int NetDeviceID,
	int NetOwner,
	int OwnerNetID,
	int DataID,
	int actint_type,
	int actint_data0,
	int actint_data1,
	int CreateMode,
	int OutFlag,
	int Status,
	int Visibility,
	const char *extra = 0
);

// zmod
int send_server_data(
	char *name,
	ServerData *data,
	zServerData *zdata,
	vangers::network::NetworkSessionContext &session
); // returns 1 if _You_'ve configured server, otherwise data and name will be changed
int is_current_server_configured(
	char *name,
	ServerData *data,
	zServerData *zdata,
	vangers::network::NetworkSessionContext &session
);						   // changes name and data if server is configured
void void_network_quant(); // receives messages only

int NetInit(ServerFindChain *p);
// Filled when a connection fails after the TCP handshake (protocol mismatch,
// rejected handshake, silent server). Empty for ordinary connection failures.
extern std::string network_last_connect_error;

#ifndef CLOCK
#	define CLOCK() (SDL_GetTicks() * 18 / 1000)
#endif
#define LOCAL_CLOCK() static_cast<unsigned int>(round(SDL_GetTicks() * (256. / 1000)))
#define GLOBAL_CLOCK() (LOCAL_CLOCK() - static_cast<unsigned int>(global_clock_tau))
#define age_of_current_game() (((int)GLOBAL_CLOCK() - (int)game_birth_time_offset) >> 8)
// #define age_of_current_game() (((int)((SDL_GetTicks()/1000.0) - global_clock_tau) -
// (int)game_birth_time_offset) >> 8)

#define START_TIMER(interval) Uint64 _end_time_ = SDL_GetTicks() + (interval);
#define CHECK_TIMER() (SDL_GetTicks() < _end_time_)
#define IS_FUTURE(time) ((time) > SDL_GetTicks())
#define IS_PAST(time) (SDL_GetTicks() > (time))

/*****************************************************************
				Externs
*****************************************************************/
extern char *host_name;
extern int host_port;
extern char *proxy_name;
extern int proxy_port;
extern int non_blocking_mode;
extern InputEventBuffer events_in;
extern OutputEventBuffer events_out;
extern int global_clock_tau;
extern int time_interval_t0;
extern unsigned int game_birth_time_offset;
extern XBuffer network_analysis_buffer;
extern int average_lag;
extern XQueue<Uint64> lag_averaging_t0;

extern int zGameBirthTime;
extern const char *CurPlayerName;

extern PlayerBody my_player_body;
extern PlayerData *my_player_data;
extern PlayersList players_list;
extern ServerData my_server_data;
extern ServersList avaible_servers;
extern MessageDispatcher message_dispatcher;

// zmod
extern zServerData z_my_server_data;
extern zCreateObjectQueue *z_create_object_queue;

/*****************************************************************
 Структура идентификатора объекта:
 [признак глобальности - 1][station - 5][world - 4][тип объекта - 6][counter - 16]
 первые восемь типов - личные вещи игрока
 [1 - 10] - автоматически удаляемые типы
station = 00000 - объект, не имеющий создателя
всего может быть 31 игрок, [1 - 31]
*****************************************************************/

extern int LocalStationCounter[MAX_NID_OBJECT];
extern int object_ID_offsets[16];
extern int stuff_ID_offsets;

#define CREATE_NET_ID(d)                                                                             \
	((++LocalStationCounter[(d & (~(1 << 31))) >> 16] & 0xffff) | d |                               \
		vangers::legacy::local_net_environment())
#define CREATE_STUFF_NET_ID(d)                                                                       \
	(((++LocalStationCounter[(d & (~(1 << 31))) >> 16] + stuff_ID_offsets) & 0xffff) | d |          \
		vangers::legacy::local_net_environment())
#define GET_NETWORK_ID(d) (d & ((63 << 16) | (1 << 31)))
#define GET_COUNTER_INDEX(d) ((d & (~(1 << 31))) >> 16)

const int NET_SBUNCH_COUNTER = 83;

void NetCheckRemovePlayer(PlayerData *p);
#endif
