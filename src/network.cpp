// zmod
#include "zmod_client.h"

#ifdef _NetRally_
#	include "NetRally.h"
#else
#	include "global.h"
#	include "lang.h"
#	include "3d/3d_math.h"
#	include "sound/hsound.h"
#endif

#include "network.h"
#include "network_cancel.h"
#include "network_object.h"
#include "network_object_store.h"
#include "network_game_settings.h"
#include "network_game_mode_runtime.h"
#include "network_live.h"
#include "network_mod_manifest.h"
#include "network_protocol.h"
#include "script/game_mode.h"
#include "runtime.h"
#include "legacy/legacy_state.h"
#include "terra/vmap.h"
#include "xgraph.h"
#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#ifdef VANGERS_SCRIPTING
#	include "script/live_session.h"
#	include "uvs/live_bridge.h"
#endif

extern int MP_GAME;
extern XStream fout;
extern int frame;
extern int GlobalExit;

#define CLIENT_VERSION vangers::network::kProtocolVersion
#define SERVER_VERSION vangers::network::kProtocolVersion

// zmod
int zserver_version = 0;
int server_supports_mods = 0;
int server_supports_game_config = 0;
int server_supports_entities = 0;
static vangers::network::NetworkGameSettings active_game_settings;
static bool active_game_settings_valid = false;

#define PLAYER_REMOVAL_EVENT(p)  \
	{                            \
		NetCheckRemovePlayer(p); \
	}

#ifdef _LEGACY_VS_DEBUG
#	define EVENTS_LOG
#	define _FOUT_
#endif

#ifdef EVENTS_LOG
#	define IN_EVENTS_LOG(id)                                                              \
		{                                                                                  \
			fout < "\t\t\t> [" <= (GLOBAL_CLOCK() >> 8) < ":" <= frame < "]" < #id < "\n"; \
		}
#	define IN_EVENTS_LOG1(id, code)                                                         \
		{                                                                                    \
			fout < "\t\t\t> [" <= (GLOBAL_CLOCK() >> 8) < ":" <= frame < "]" < #id < ": " <= \
				code < "\n";                                                                 \
		}
#	define OUT_EVENTS_LOG(id)                                                       \
		{                                                                            \
			fout < "< [" <= (GLOBAL_CLOCK() >> 8) < ":" <= frame < "]" < #id < "\n"; \
		}
#	define OUT_EVENTS_LOG1(id, code)                                                         \
		{                                                                                     \
			fout < "< [" <= (GLOBAL_CLOCK() >> 8) < ":" <= frame < "]" < #id < ": " <= code < \
				"\n";                                                                         \
		}
#else
#	define IN_EVENTS_LOG(id)
#	define IN_EVENTS_LOG1(id, code)
#	define OUT_EVENTS_LOG(id)
#	define OUT_EVENTS_LOG1(id, code)
#endif

#define DOUT(str)                 \
	{                             \
		std::cout << str << "\n"; \
	}
#define DOUT1(str, code)                                \
	{                                                   \
		std::cout << str << ", code: " << code << "\n"; \
	}

const int IN_BUFFER_SIZE = 128000;
const int OUT_BUFFER_SIZE = 256000;

#ifdef _ROAD_
extern int iProxyUsage;
extern char *iProxyServer;
extern int iProxyPort;
#else
int iProxyUsage = 1;
#	define iProxyServer proxy_name
#	define iProxyPort proxy_port
int proxy_port = 1080;
char *proxy_name = 0;
#endif

int non_blocking_mode = 1;
int enable_transferring = 0;
int enable_send = 1;
int average_lag = 0;
XQueue<Uint64> lag_averaging_t0(32);

int global_clock_tau = 0;
unsigned int game_birth_time_offset;
double response_time = 0;
double time_synchronization_sigma;

int n_sended_events, n_sended_bytes;
int n_received_events, n_received_bytes;
Uint64 network_clock;
int network_frame;
int n_sended_events_global, n_sended_bytes_global;
int n_received_events_global, n_received_bytes_global;
Uint64 network_clock_global;
int network_frame_global;
int delay_time, delay_time_global;
int delay_time_counter, delay_time_counter_global;
int now_unsent_size, global_unsent_size = 0;
int set_world_status = 0;

enum NetworkSnapshotState {
	NETWORK_SNAPSHOT_IDLE = 0,
	NETWORK_SNAPSHOT_WAIT_BEGIN = 1,
	NETWORK_SNAPSHOT_LOADING = 2
};

static int network_snapshot_state = NETWORK_SNAPSHOT_IDLE;
static int network_snapshot_world = -1;

XBuffer network_analysis_buffer(10000);

ServersList avaible_servers;

// zmod
zServerData z_my_server_data;
zCreateObjectQueue *z_create_object_queue;


static Uint64 total_players_data_list_query_last_time = 0;
static int total_players_data_list_query_pending = 0;
static const unsigned int TOTAL_PLAYERS_DATA_LIST_QUERY_RETRY_MS = 1000;

MessageDispatcher message_dispatcher;

ServerFindChain current_server_addr;
int number_of_reconnection_attempt = 5;
std::string network_last_connect_error;


#ifndef GIT_COMMIT_HASH
#	define GIT_COMMIT_HASH "unknown"
#endif
#ifndef GITHUB_COMMIT_HASH
#	define GITHUB_COMMIT_HASH ""
#endif
#ifndef GIT_BRANCH
#	define GIT_BRANCH "unknown"
#endif
#ifndef GITHUB_BRANCH
#	define GITHUB_BRANCH ""
#endif

static FILE *network_log_file = NULL;
static Uint64 network_log_last_flush = 0;
static unsigned int network_log_skipped_update_count = 0;
static Uint64 network_log_skipped_update_last_ms = 0;
static int network_log_last_world = -1000000;

static const char *network_event_name(int event_ID) {
	int event = (event_ID & AUXILIARY_EVENT) ? event_ID : (event_ID & (~ECHO_EVENT));
	switch (event) {
	case CREATE_OBJECT:
		return "CREATE_OBJECT";
	case DELETE_OBJECT:
		return "DELETE_OBJECT";
	case UPDATE_OBJECT:
		return "UPDATE_OBJECT";
	case HIDE_OBJECT:
		return "HIDE_OBJECT";
	case GAMES_LIST_QUERY:
		return "GAMES_LIST_QUERY";
	case TOP_LIST_QUERY:
		return "TOP_LIST_QUERY";
	case ATTACH_TO_GAME:
		return "ATTACH_TO_GAME";
	case RESTORE_CONNECTION:
		return "RESTORE_CONNECTION";
	case CLOSE_SOCKET:
		return "CLOSE_SOCKET";
	case REGISTER_NAME:
		return "REGISTER_NAME";
	case SERVER_TIME_QUERY:
		return "SERVER_TIME_QUERY";
	case SET_WORLD:
		return "SET_WORLD";
	case LEAVE_WORLD:
		return "LEAVE_WORLD";
	case SET_POSITION:
		return "SET_POSITION";
	case TOTAL_PLAYERS_DATA_QUERY:
		return "TOTAL_PLAYERS_DATA_QUERY";
	case SET_GAME_DATA:
		return "SET_GAME_DATA";
	case GET_GAME_DATA:
		return "GET_GAME_DATA";
	case SET_PLAYER_DATA:
		return "SET_PLAYER_DATA";
	case DIRECT_SENDING:
		return "DIRECT_SENDING";
	case ITEM_TRANSFER:
		return "ITEM_TRANSFER";
	case MOD_MANIFEST:
		return "MOD_MANIFEST";
	case GAME_SETTINGS_QUERY:
		return "GAME_SETTINGS_QUERY";
	case OBJECT_TYPES:
		return "OBJECT_TYPES";
	case OBJECT_CREATE:
		return "OBJECT_CREATE";
	case OBJECT_UPDATE:
		return "OBJECT_UPDATE";
	case OBJECT_DELETE:
		return "OBJECT_DELETE";
	case GAMES_LIST_RESPONSE:
		return "GAMES_LIST_RESPONSE";
	case TOP_LIST_RESPONSE:
		return "TOP_LIST_RESPONSE";
	case TOTAL_LIST_OF_PLAYERS_DATA:
		return "TOTAL_LIST_OF_PLAYERS_DATA";
	case ATTACH_TO_GAME_RESPONSE:
		return "ATTACH_TO_GAME_RESPONSE";
	case RESTORE_CONNECTION_RESPONSE:
		return "RESTORE_CONNECTION_RESPONSE";
	case SERVER_TIME:
		return "SERVER_TIME";
	case SERVER_TIME_RESPONSE:
		return "SERVER_TIME_RESPONSE";
	case SET_WORLD_RESPONSE:
		return "SET_WORLD_RESPONSE";
	case GAME_DATA_RESPONSE:
		return "GAME_DATA_RESPONSE";
	case DIRECT_RECEIVING:
		return "DIRECT_RECEIVING";
	case PLAYERS_NAME:
		return "PLAYERS_NAME";
	case PLAYERS_POSITION:
		return "PLAYERS_POSITION";
	case PLAYERS_WORLD:
		return "PLAYERS_WORLD";
	case PLAYERS_STATUS:
		return "PLAYERS_STATUS";
	case PLAYERS_DATA:
		return "PLAYERS_DATA";
	case PLAYERS_RATING:
		return "PLAYERS_RATING";
	case WORLD_SNAPSHOT_BEGIN:
		return "WORLD_SNAPSHOT_BEGIN";
	case WORLD_SNAPSHOT_END:
		return "WORLD_SNAPSHOT_END";
	case ITEM_STATE:
		return "ITEM_STATE";
	case ITEM_REMOVED:
		return "ITEM_REMOVED";
	case MOD_MANIFEST_ACK:
		return "MOD_MANIFEST_ACK";
	case GAME_SETTINGS_RESPONSE:
		return "GAME_SETTINGS_RESPONSE";
	case OBJECT_TYPES_ACK:
		return "OBJECT_TYPES_ACK";
	case OBJECT_CREATED:
		return "OBJECT_CREATED";
	case OBJECT_UPDATED:
		return "OBJECT_UPDATED";
	case OBJECT_REMOVED:
		return "OBJECT_REMOVED";
	case OBJECT_SNAPSHOT:
		return "OBJECT_SNAPSHOT";
	case OBJECT_REJECTED:
		return "OBJECT_REJECTED";
	case HOST_CHANGED:
		return "HOST_CHANGED";
	case zSERVER_VERSION_RESPONSE:
		return "zSERVER_VERSION_RESPONSE";
	case zGAME_DATA_RESPONSE:
		return "zGAME_DATA_RESPONSE";
	case zTIME_RESPONSE:
		return "zTIME_RESPONSE";
	case zCREATE_OBJECT_BY_CLIENT:
		return "zCREATE_OBJECT_BY_CLIENT";
	case zCREATE_OBJECT_BY_SERVER:
		return "zCREATE_OBJECT_BY_SERVER";
	default:
		return "UNKNOWN_EVENT";
	}
}

static const char *network_object_type_name(int object_ID) {
	switch (GET_NETWORK_ID(object_ID)) {
	case NID_GLOBAL:
		return "GLOBAL";
	case NID_DEVICE:
		return "DEVICE";
	case NID_SLOT:
		return "SLOT";
	case NID_SHELL:
		return "SHELL";
	case NID_VANGER:
		return "VANGER";
	case NID_STUFF:
		return "STUFF";
	case NID_SENSOR:
		return "SENSOR";
	case NID_TNT:
		return "TNT";
	case NID_TERRAIN:
		return "TERRAIN";
	default:
		return "UNKNOWN";
	}
}

static int network_log_should_log_object_event(int event_ID, int object_ID) {
	int event = event_ID & (~ECHO_EVENT);
	if (event != UPDATE_OBJECT)
		return 1;

	switch (GET_NETWORK_ID(object_ID)) {
	case NID_GLOBAL:
	case NID_DEVICE:
	case NID_SLOT:
	case NID_VANGER:
	case NID_STUFF:
		return 1;
	default:
		return 0;
	}
}

static void network_log_timestamp(char *buf, size_t size) {
	using namespace std::chrono;
	system_clock::time_point now = system_clock::now();
	time_t tt = system_clock::to_time_t(now);
	int ms = (int)(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);
	struct tm tmv;
#ifdef _WIN32
	gmtime_s(&tmv, &tt);
#else
	gmtime_r(&tt, &tmv);
#endif
	snprintf(
		buf,
		size,
		"%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
		tmv.tm_year + 1900,
		tmv.tm_mon + 1,
		tmv.tm_mday,
		tmv.tm_hour,
		tmv.tm_min,
		tmv.tm_sec,
		ms
	);
}

static void network_log_server_address(const ServerFindChain *p, char *buf, size_t size) {
	if (!p) {
		snprintf(buf, size, "<unknown>");
		return;
	}
	if (p->domain_name)
		snprintf(buf, size, "%s:%d", p->domain_name, p->port);
	else
		snprintf(
			buf,
			size,
			"%d.%d.%d.%d:%d",
			p->IP & 0xff,
			(p->IP >> 8) & 0xff,
			(p->IP >> 16) & 0xff,
			(p->IP >> 24) & 0xff,
			p->port
		);
}

static const char *network_build_hash() {
	return GITHUB_COMMIT_HASH[0] ? GITHUB_COMMIT_HASH : GIT_COMMIT_HASH;
}

static const char *network_build_branch() {
	return GITHUB_BRANCH[0] ? GITHUB_BRANCH : GIT_BRANCH;
}

static void network_log_vprintf(const char *tag, const char *fmt, va_list args) {
	if (!network_log_file)
		return;

	char ts[64];
	network_log_timestamp(ts, sizeof(ts));
	if (network_log_last_world != vangers::legacy::current_world()) {
		fprintf(
			network_log_file,
			"[%s tick=%d frame=%d world=%d station=%d] CONTEXT CurrentWorld changed old=%d "
			"new=%d\n",
			ts,
			(int)GLOBAL_CLOCK(),
			frame,
			vangers::legacy::current_world(),
			vangers::legacy::global_station(),
			network_log_last_world,
			vangers::legacy::current_world()
		);
		network_log_last_world = vangers::legacy::current_world();
	}
	fprintf(
		network_log_file,
		"[%s tick=%d frame=%d world=%d station=%d] %s ",
		ts,
		(int)GLOBAL_CLOCK(),
		frame,
		vangers::legacy::current_world(),
		vangers::legacy::global_station(),
		tag ? tag : "NET"
	);
	vfprintf(network_log_file, fmt, args);
	fputc('\n', network_log_file);

	Uint64 now = SDL_GetTicks();
	if (now - network_log_last_flush > 1000) {
		fflush(network_log_file);
		network_log_last_flush = now;
	}
}

void network_log_printf(const char *tag, const char *fmt, ...) {
	va_list args;
	va_start(args, fmt);
	network_log_vprintf(tag, fmt, args);
	va_end(args);
}

static void network_log_open(const ServerFindChain *p, const char *reason) {
	if (network_log_file) {
		fflush(network_log_file);
		fclose(network_log_file);
		network_log_file = NULL;
	}

	network_log_file = fopen("network-client.log", "w");
	network_log_last_flush = SDL_GetTicks();
	network_log_skipped_update_count = 0;
	network_log_skipped_update_last_ms = network_log_last_flush;
	network_log_last_world = vangers::legacy::current_world();
	if (!network_log_file)
		return;

	char server[256];
	network_log_server_address(p, server, sizeof(server));
	network_log_printf(
		"client_start",
		"reason=%s build_hash=%s branch=%s protocol_version=%d/%d zserver_version=%d "
		"fps_mode=%.0ffps fps_coeff=%.3f resolution=%dx%d server_address=%s game_id=%d "
		"player_name=\"%s\" GlobalStationID=%d CurrentWorld=%d",
		reason ? reason : "connect",
		network_build_hash(),
		network_build_branch(),
		CLIENT_VERSION,
		SERVER_VERSION,
		zserver_version,
		vangers::legacy::game_time_coeff() > 1.5 ? 60.0 : 20.0,
		vangers::legacy::game_time_coeff(),
		XGR_MAXX,
		XGR_MAXY,
		server,
		p ? p->game_ID : current_server_addr.game_ID,
		CurPlayerName ? CurPlayerName : "",
		vangers::legacy::global_station(),
		vangers::legacy::current_world()
	);
}

static void network_log_close(const char *reason) {
	if (!network_log_file)
		return;
	network_log_printf("client_stop", "reason=%s", reason ? reason : "close");
	fflush(network_log_file);
	fclose(network_log_file);
	network_log_file = NULL;
}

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
	const char *decision
) {
	int event = event_ID & (~ECHO_EVENT);
	if (!network_log_should_log_object_event(event, object_ID)) {
		network_log_skipped_update_count++;
		Uint64 now = SDL_GetTicks();
		if (now - network_log_skipped_update_last_ms > 5000) {
			network_log_printf(
				direction ? direction : "OBJ",
				"%s summary skipped_ordinary_updates=%u",
				network_event_name(event),
				network_log_skipped_update_count
			);
			network_log_skipped_update_count = 0;
			network_log_skipped_update_last_ms = now;
		}
		return;
	}

	network_log_printf(
		direction ? direction : "OBJ",
		"%s id=0x%08X id_dec=%d station=%d world=%d type=%s type_id=%d counter=%d is_global=%d "
		"is_private=%d is_players_object=%d is_static=%d creator=%d time=%d x=%d y=%d radius=%d "
		"body_size=%d current_world=%d decision=%s",
		network_event_name(event),
		(unsigned int)object_ID,
		object_ID,
		GET_STATION(object_ID),
		GET_WORLD(object_ID),
		network_object_type_name(object_ID),
		(object_ID >> 16) & 63,
		object_ID & 0xffff,
		!NON_GLOBAL_OBJECT(object_ID),
		!!PRIVATE_OBJECT(object_ID),
		!!PLAYERS_OBJECT(object_ID),
		!NON_STATIC(object_ID),
		creator,
		time,
		x,
		y,
		radius,
		body_size,
		vangers::legacy::current_world(),
		decision ? decision : "parsed"
	);
}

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
	const char *extra
) {
	network_log_printf(
		tag ? tag : "ITEM",
		"NetID=0x%08X NetID_dec=%d NetDeviceID=0x%08X NetDeviceID_dec=%d NetOwner=0x%08X "
		"NetOwner_dec=%d OwnerNetID=0x%08X OwnerNetID_dec=%d DataID=%d ActIntBuffer.type=%d "
		"ActIntBuffer.data0=%d ActIntBuffer.data1=%d CreateMode=%d OutFlag=%d Status=0x%X "
		"Visibility=%d current_world=%d %s",
		(unsigned int)NetID,
		NetID,
		(unsigned int)NetDeviceID,
		NetDeviceID,
		(unsigned int)NetOwner,
		NetOwner,
		(unsigned int)OwnerNetID,
		OwnerNetID,
		DataID,
		actint_type,
		actint_data0,
		actint_data1,
		CreateMode,
		OutFlag,
		Status,
		Visibility,
		vangers::legacy::current_world(),
		extra ? extra : ""
	);
}

static const char *network_snapshot_state_name(int state) {
	switch (state) {
	case NETWORK_SNAPSHOT_IDLE:
		return "idle";
	case NETWORK_SNAPSHOT_WAIT_BEGIN:
		return "wait_begin";
	case NETWORK_SNAPSHOT_LOADING:
		return "loading";
	default:
		return "unknown";
	}
}

static void network_snapshot_reset(const char *reason) {
	if (network_snapshot_state != NETWORK_SNAPSHOT_IDLE || network_snapshot_world != -1) {
		network_log_printf(
			"SNAPSHOT",
			"state=%s world=%d decision=reset reason=%s",
			network_snapshot_state_name(network_snapshot_state),
			network_snapshot_world,
			reason ? reason : "unknown"
		);
	}
	network_snapshot_state = NETWORK_SNAPSHOT_IDLE;
	network_snapshot_world = -1;
}

static void network_snapshot_wait_for_world(int world, const char *reason) {
	network_snapshot_state = NETWORK_SNAPSHOT_WAIT_BEGIN;
	network_snapshot_world = world;
	network_log_printf(
		"SNAPSHOT",
		"state=%s world=%d decision=wait_for_begin reason=%s",
		network_snapshot_state_name(network_snapshot_state),
		network_snapshot_world,
		reason ? reason : "unknown"
	);
}

static int network_snapshot_waiting_for_begin() {
	return network_snapshot_state == NETWORK_SNAPSHOT_WAIT_BEGIN;
}

static int network_snapshot_loading() {
	return network_snapshot_state == NETWORK_SNAPSHOT_LOADING;
}

static int network_snapshot_should_ignore_before_begin() {
	return network_snapshot_state == NETWORK_SNAPSHOT_WAIT_BEGIN;
}

static void network_snapshot_begin(int world) {
	if (world != vangers::legacy::current_world()) {
		network_log_printf(
			"SNAPSHOT",
			"state=%s expected_world=%d marker_world=%d current_world=%d "
			"decision=ignored_wrong_world marker=begin",
			network_snapshot_state_name(network_snapshot_state),
			network_snapshot_world,
			world,
			vangers::legacy::current_world()
		);
		return;
	}

	if (network_snapshot_state == NETWORK_SNAPSHOT_LOADING) {
		network_log_printf(
			"SNAPSHOT",
			"state=%s world=%d marker_world=%d decision=duplicate_begin",
			network_snapshot_state_name(network_snapshot_state),
			network_snapshot_world,
			world
		);
		return;
	}

	if (network_snapshot_state == NETWORK_SNAPSHOT_IDLE) {
		network_log_printf(
			"SNAPSHOT",
			"state=%s world=%d marker_world=%d decision=unexpected_begin_but_accept",
			network_snapshot_state_name(network_snapshot_state),
			network_snapshot_world,
			world
		);
	}

	if (network_snapshot_state == NETWORK_SNAPSHOT_WAIT_BEGIN && network_snapshot_world != world) {
		network_log_printf(
			"SNAPSHOT",
			"state=%s expected_world=%d marker_world=%d current_world=%d "
			"decision=unexpected_begin_world_but_accept_current",
			network_snapshot_state_name(network_snapshot_state),
			network_snapshot_world,
			world,
			vangers::legacy::current_world()
		);
	}

	network_snapshot_state = NETWORK_SNAPSHOT_LOADING;
	network_snapshot_world = world;
	network_log_printf(
		"SNAPSHOT",
		"state=%s world=%d decision=begin",
		network_snapshot_state_name(network_snapshot_state),
		network_snapshot_world
	);
}

static void network_snapshot_end(int world) {
	if (network_snapshot_state == NETWORK_SNAPSHOT_IDLE) {
		network_log_printf(
			"SNAPSHOT",
			"state=%s world=%d marker_world=%d decision=unexpected_end_ignored",
			network_snapshot_state_name(network_snapshot_state),
			network_snapshot_world,
			world
		);
		return;
	}

	if (world != vangers::legacy::current_world() ||
		(network_snapshot_world != -1 && network_snapshot_world != world)) {
		network_log_printf(
			"SNAPSHOT",
			"state=%s expected_world=%d marker_world=%d current_world=%d "
			"decision=unexpected_end_wrong_world",
			network_snapshot_state_name(network_snapshot_state),
			network_snapshot_world,
			world,
			vangers::legacy::current_world()
		);
		return;
	}

	network_log_printf(
		"SNAPSHOT",
		"state=%s world=%d marker_world=%d decision=end",
		network_snapshot_state_name(network_snapshot_state),
		network_snapshot_world,
		world
	);
	network_snapshot_state = NETWORK_SNAPSHOT_IDLE;
	network_snapshot_world = -1;
}

static void network_snapshot_log_marker(int event_ID, int body_size, int marker_world) {
	network_log_printf(
		"IN",
		"%s body_size=%d marker_world=%d snapshot_state=%s snapshot_world=%d",
		network_event_name(event_ID),
		body_size,
		marker_world,
		network_snapshot_state_name(network_snapshot_state),
		network_snapshot_world
	);
}

extern void *XGR_hWnd;
namespace KDWIN {

// PROCESS_INFORMATION ProcessInformation;
// STARTUPINFO StartUpInfo;

int create_server(int port) {
	if (XSocketLocalHostAddress.empty())
		ErrH.Abort(
			"You have an incompatible network configuration. Please consult Readme.txt on how to "
			"configure your network for Vangers multiplayer."
		);
	avaible_servers.clear_states();
	if (avaible_servers.talk_to_server(0, port, XSocketLocalHostAddress.data(), 1))
		return avaible_servers.size();

	destroy_server(); // if  You've already created server on another port

	XBuffer cmd_line;
	cmd_line < "MP_SERVER\\VangersServer.exe /t900 /i /p" <= port;

	/*	ZeroMemory(&StartUpInfo,sizeof(STARTUPINFO));
		StartUpInfo.cb = sizeof(STARTUPINFO);
		StartUpInfo.dwFlags = STARTF_USESHOWWINDOW;
		StartUpInfo.wShowWindow = SW_HIDE;
		 if(CreateProcess(
						0,	// pointer to name of executable module
						cmd_line.GetBuf(),	// pointer to command line string
						0,	// pointer to process security attributes
						0,	// pointer to thread security attributes
						0,	// handle inheritance flag
	//zmod
	//                  NORMAL_PRIORITY_CLASS,  // creation flags //zMod
						HIGH_PRIORITY_CLASS,  // creation flags //zMod
						0,	// pointer to new environment block
						0,	// pointer to current directory name
						&StartUpInfo,	// pointer to STARTUPINFO
						&ProcessInformation	// pointer to PROCESS_INFORMATION
						)){
			CloseHandle(ProcessInformation.hThread);

			if(avaible_servers.talk_to_server(XSocketLocalHostADDR,port,0,1))
				return avaible_servers.size();
			}
	*/
	return 0;
}
void destroy_server() {
/*	HANDLE hProcess = ProcessInformation.hProcess;
	if(hProcess){
//		TerminateProcess(ProcessInformation.hProcess,0);
		CloseHandle(ProcessInformation.hProcess);
		}
*/}
} // namespace KDWIN
/*****************************************************************
				ServerFindChain
*****************************************************************/
ServerFindChain::ServerFindChain(
	int IP,
	int port,
	char *domain_name,
	int game_ID,
	char *game_name
) {
	ServerFindChain::domain_name = domain_name;
	ServerFindChain::IP = IP;
	ServerFindChain::port = port;
	ServerFindChain::game_ID = game_ID;
	configured = 0;
	prev = next = 0;
	list = 0;
	XBuffer str_buf;
	if (!game_ID) {
		if (lang() == RUSSIAN) {
			// CP866 Новая игра на
			const unsigned char new_game_on[] = {0x8D,
				0xAE,
				0xA2,
				0xA0,
				0xEF,
				0x20,
				0xA8,
				0xA3,
				0xE0,
				0xA0,
				0x20,
				0xAD,
				0xA0,
				0x20,
				0x00};
			str_buf < (const char *)new_game_on;
		} else {
			str_buf < "New Game on ";
		}
	}
	if (!game_name)
		if (domain_name)
			str_buf < domain_name;
		else
			str_buf <= (IP & 0xff) < "." <= ((IP >> 8) & 0xff) < "." <= ((IP >> 16) & 0xff) < "." <=
				((IP >> 24) & 0xff);
	else
		str_buf < game_name;
	strncpy(name, str_buf.GetBuf(), 50);
	name[50] = 0;
}
ServerFindChain::~ServerFindChain() {}

// socks proxies handled by tsocks/FreeCap
void ServerFindChain::connect(XSocket &target) {
	XSocket socket;
	if (IP)
		socket.open(IP, port);
	else
		// 		if(!iProxyUsage || !iProxyServer)
		socket.open(domain_name, port);
	// 		else
	// 			socket.open_by_socks5(domain_name,port,iProxyServer,iProxyPort);
	target = std::move(socket);
}

/*****************************************************************
				Servers List
*****************************************************************/
static std::vector<vangers::network::NetworkModEntry> CollectNetworkModEntries() {
	std::vector<vangers::network::NetworkModEntry> entries;
#ifdef VANGERS_SCRIPTING
	if (auto *session = uvsLiveScriptingSession()) {
		for (const vangers::script::LiveModManifestEntry &mod : session->NetworkMods()) {
			vangers::network::NetworkModEntry entry;
			entry.name = mod.name;
			entry.version = mod.version;
			entry.package_hash = mod.hash;
			entry.flags = mod.flags;
			entry.requires = mod.requires;
			entry.dependencies.reserve(mod.dependencies.size());
			for (const vangers::script::LiveModDependency &dependency : mod.dependencies) {
				entry.dependencies.push_back(
					vangers::network::NetworkModDependency{
						dependency.name, dependency.op, dependency.version
					}
				);
			}
			entries.push_back(std::move(entry));
		}
	}
#endif
	return entries;
}

static bool SendNetworkModManifest(int game_id) {
	std::vector<vangers::network::NetworkModEntry> entries = CollectNetworkModEntries();
	if (!server_supports_mods) {
		if (!entries.empty()) {
			network_last_connect_error =
				"The server does not support mod verification. Disable mods or use a "
				"compatible server.";
			network_log_printf(
				"MOD_MANIFEST",
				"result=server_unsupported mods=%d",
				static_cast<int>(entries.size())
			);
			return false;
		}
		return true;
	}

	vangers::network::NetworkModManifest manifest;
	manifest.game_id = static_cast<std::uint32_t>(game_id);
	manifest.entries = std::move(entries);
	vangers::network::FinalizeNetworkModManifest(&manifest);
	const std::vector<std::uint8_t> payload =
		vangers::network::SerializeNetworkModManifest(manifest);
	if (payload.empty() && !manifest.entries.empty()) {
		network_last_connect_error = "Unable to encode the local mod manifest.";
		network_log_printf("MOD_MANIFEST", "result=encode_failed");
		return false;
	}

	vangers::legacy::events_out().begin_event(MOD_MANIFEST);
	if (!payload.empty()) {
		vangers::legacy::events_out().write(payload.data(), static_cast<unsigned int>(payload.size()));
	}
	vangers::legacy::events_out().end_body();
	vangers::legacy::events_out().send(1);

	const int received = vangers::legacy::events_in().receive_waiting_for_event(MOD_MANIFEST_ACK, vangers::legacy::main_socket(), 1);
	if (received != MOD_MANIFEST_ACK) {
		network_last_connect_error =
			"The server did not confirm the mod manifest. Please update the server.";
		network_log_printf(
			"MOD_MANIFEST",
			"result=no_ack received=%s",
			network_event_name(received)
		);
		return false;
	}
	if (vangers::legacy::events_in().current_body_size() < 14) {
		network_last_connect_error = "The server sent a malformed mod manifest reply.";
		network_log_printf(
			"MOD_MANIFEST",
			"result=malformed_ack size=%d",
			static_cast<int>(vangers::legacy::events_in().current_body_size())
		);
		return false;
	}

	std::uint8_t ack_data[14] = {};
	vangers::legacy::events_in().read(ack_data, sizeof(ack_data));
	vangers::legacy::events_in().ignore_event();

	vangers::network::NetworkModManifestAck ack;
	std::string ack_error;
	if (!vangers::network::ParseNetworkModManifestAck(
			ack_data,
			sizeof(ack_data),
			&ack,
			&ack_error
		)) {
		network_last_connect_error = "The server sent an invalid mod manifest reply.";
		network_log_printf(
			"MOD_MANIFEST",
			"result=invalid_ack error=%s",
			ack_error.c_str()
		);
		return false;
	}

	network_log_printf(
		"MOD_MANIFEST",
		"result=%s game_id=%u hash=%llu expected=%llu reason=%d mods=%d",
		ack.status == vangers::network::kModManifestStatusAccepted ? "accepted" : "rejected",
		ack.game_id,
		static_cast<unsigned long long>(manifest.hash),
		static_cast<unsigned long long>(ack.expected_hash),
		static_cast<int>(ack.reason),
		static_cast<int>(manifest.entries.size())
	);

	if (ack.status != vangers::network::kModManifestStatusAccepted) {
		switch (ack.reason) {
		case vangers::network::kModManifestReasonMismatch:
			network_last_connect_error =
				"The server uses a different mod set. Install the same mods and try again.";
			break;
		case vangers::network::kModManifestReasonUnknownGame:
			network_last_connect_error = "The selected game no longer exists.";
			break;
		case vangers::network::kModManifestReasonInGame:
			network_last_connect_error = "Already attached to a game.";
			break;
		default:
			network_last_connect_error = "The server rejected the mod set.";
			break;
		}
		return false;
	}
	return true;
}

static std::string selected_mod_game_mode;

const char *network_get_game_mode() {
	return selected_mod_game_mode.c_str();
}

void network_set_game_mode(const char *name) {
	selected_mod_game_mode = name == nullptr ? "" : name;
}

static int GameTypeForModeBase(const std::string &base) {
	if (base == "van_war") {
		return VAN_WAR;
	}
	if (base == "mechosoma") {
		return MECHOSOMA;
	}
	if (base == "passembloss") {
		return PASSEMBLOSS;
	}
	if (base == "huntage") {
		return HUNTAGE;
	}
	if (base == "mustodont") {
		return MUSTODONT;
	}
	return -1;
}

static const vangers::script::GameModeDefinition *FindNetworkGameMode(
	std::string_view name
) {
#ifdef VANGERS_SCRIPTING
	auto *session = uvsLiveScriptingSession();
	if (session == nullptr) {
		return nullptr;
	}
	if (const vangers::script::GameModeDefinition *mode =
			session->ModGameModes().Find(name)) {
		return mode;
	}
	return session->Data().FindGameMode(name);
#else
	(void)name;
	return nullptr;
#endif
}

static const vangers::script::GameModeDefinition *ActiveNetworkGameMode() {
#ifdef VANGERS_SCRIPTING
	if (selected_mod_game_mode.empty()) {
		const char *environment = std::getenv("VANGERS_GAME_MODE");
		if (environment != nullptr && *environment != '\0') {
			selected_mod_game_mode = environment;
		}
	}
	if (selected_mod_game_mode.empty()) {
		return nullptr;
	}
	const vangers::script::GameModeDefinition *mode =
		FindNetworkGameMode(selected_mod_game_mode);
	if (mode == nullptr) {
		return nullptr;
	}
	if (!mode->compatibility.legacy_base.empty() &&
		GameTypeForModeBase(mode->compatibility.legacy_base) != vangers::legacy::my_server_data().GameType) {
		return nullptr;
	}
	return mode;
#else
	return nullptr;
#endif
}

static vangers::network::NetworkGameSettingsHashes LocalModHashes() {
#ifdef VANGERS_SCRIPTING
	if (auto *session = uvsLiveScriptingSession()) {
		const vangers::script::ModHashSet hashes = session->AggregateModHashes();
		return {hashes.mod_schema_hash, hashes.behavior_hash};
	}
#endif
	return {};
}

static vangers::network::NetworkGameSettings BuildLegacyNetworkGameSettings(
	const vangers::network::NetworkGameSettingsHashes &hashes
) {
	vangers::network::NetworkGameSettingsSource source;
	source.game_type = vangers::legacy::my_server_data().GameType;
	switch (vangers::legacy::my_server_data().GameType) {
	case VAN_WAR:
		source.initial_cash = vangers::legacy::my_server_data().Van_War.InitialCash;
		source.artefacts_using = vangers::legacy::my_server_data().Van_War.ArtefactsUsing;
		source.in_escave_time = vangers::legacy::my_server_data().Van_War.InEscaveTime;
		source.color = vangers::legacy::my_server_data().Van_War.Color;
		source.mode_values[0] = vangers::legacy::my_server_data().Van_War.Nascency;
		source.mode_values[1] = vangers::legacy::my_server_data().Van_War.TeamMode;
		source.mode_values[2] = vangers::legacy::my_server_data().Van_War.WorldAccess;
		source.mode_values[3] = vangers::legacy::my_server_data().Van_War.MaxKills;
		source.mode_values[4] = vangers::legacy::my_server_data().Van_War.MaxTime;
		break;
	case MECHOSOMA:
		source.initial_cash = vangers::legacy::my_server_data().Mechosoma.InitialCash;
		source.artefacts_using = vangers::legacy::my_server_data().Mechosoma.ArtefactsUsing;
		source.in_escave_time = vangers::legacy::my_server_data().Mechosoma.InEscaveTime;
		source.color = vangers::legacy::my_server_data().Mechosoma.Color;
		source.mode_values[0] = vangers::legacy::my_server_data().Mechosoma.World;
		source.mode_values[1] = vangers::legacy::my_server_data().Mechosoma.ProductQuantity1;
		source.mode_values[2] = vangers::legacy::my_server_data().Mechosoma.ProductQuantity2;
		source.mode_values[3] = vangers::legacy::my_server_data().Mechosoma.One_at_a_time;
		source.mode_values[4] = vangers::legacy::my_server_data().Mechosoma.TeamMode;
		break;
	case PASSEMBLOSS:
		source.initial_cash = vangers::legacy::my_server_data().Passembloss.InitialCash;
		source.artefacts_using = vangers::legacy::my_server_data().Passembloss.ArtefactsUsing;
		source.in_escave_time = vangers::legacy::my_server_data().Passembloss.InEscaveTime;
		source.color = vangers::legacy::my_server_data().Passembloss.Color;
		source.mode_values[0] = vangers::legacy::my_server_data().Passembloss.CheckpointsNumber;
		source.mode_values[1] = vangers::legacy::my_server_data().Passembloss.RandomEscave;
		break;
	case HUNTAGE:
		source.initial_cash = vangers::legacy::my_server_data().Huntage.InitialCash;
		source.artefacts_using = vangers::legacy::my_server_data().Huntage.ArtefactsUsing;
		source.in_escave_time = vangers::legacy::my_server_data().Huntage.InEscaveTime;
		source.color = vangers::legacy::my_server_data().Huntage.Color;
		break;
	case MUSTODONT:
		source.initial_cash = vangers::legacy::my_server_data().Mustodont.InitialCash;
		source.artefacts_using = vangers::legacy::my_server_data().Mustodont.ArtefactsUsing;
		source.in_escave_time = vangers::legacy::my_server_data().Mustodont.InEscaveTime;
		source.color = vangers::legacy::my_server_data().Mustodont.Color;
		source.mode_values[0] = vangers::legacy::my_server_data().Mustodont.UniqueMechosName;
		source.mode_values[1] = vangers::legacy::my_server_data().Mustodont.TeamMode;
		break;
	default:
		break;
	}
	return vangers::network::BuildNetworkGameSettings(source, hashes);
}

static vangers::network::NetworkGameSettings BuildLocalNetworkGameSettings() {
	const vangers::network::NetworkGameSettingsHashes hashes = LocalModHashes();
	const vangers::network::NetworkGameSettings legacy = BuildLegacyNetworkGameSettings(hashes);
	const vangers::script::GameModeDefinition *mode = ActiveNetworkGameMode();
	if (mode == nullptr) {
		return legacy;
	}

	// Legacy fields keep their UI values; mode-only settings fall back to the
	// schema/default values. Types must match so a schema change cannot silently
	// reuse an unrelated legacy value.
	std::vector<vangers::network::NetworkGameSettingValue> overrides;
	for (const vangers::script::GameModeSetting &schema_field : mode->settings) {
		const auto found = std::find_if(
			legacy.settings_values.begin(),
			legacy.settings_values.end(),
			[&](const vangers::network::NetworkGameSettingValue &value) {
				return value.name == schema_field.name &&
					   value.type == static_cast<std::uint8_t>(schema_field.type);
			}
		);
		if (found != legacy.settings_values.end()) {
			overrides.push_back(*found);
		}
	}

	std::string error;
	vangers::network::NetworkGameSettings config =
		vangers::network::BuildNetworkGameSettings(*mode, overrides, hashes, &error);
	if (config.mode_name.empty()) {
		network_log_printf(
			"GAME_CONFIG", "result=build_failed mode=%s error=%s", mode->name.c_str(), error.c_str()
		);
		return legacy;
	}
	return config;
}

static vangers::network::NetworkGameSettings BuildLocalNetworkGameSettingsForServer(
	const vangers::network::NetworkGameSettings &server_config
) {
#ifdef VANGERS_SCRIPTING
	if (const vangers::script::GameModeDefinition *mode =
			FindNetworkGameMode(server_config.mode_name)) {
		std::string error;
		vangers::network::NetworkGameSettings config =
			vangers::network::BuildNetworkGameSettings(
				*mode, server_config.settings_values, LocalModHashes(), &error
			);
		if (config.mode_name.empty()) {
			network_log_printf(
				"GAME_CONFIG",
				"result=rebuild_failed mode=%s error=%s",
				server_config.mode_name.c_str(),
				error.c_str()
			);
		}
		return config;
	}
#endif
	return BuildLocalNetworkGameSettings();
}

static bool VerifyNetworkGameSettings() {
	if (!server_supports_game_config) {
		return true;
	}
	vangers::legacy::events_out().begin_event(GAME_SETTINGS_QUERY);
	vangers::legacy::events_out().end_body();
	vangers::legacy::events_out().send(1);

	const int received = vangers::legacy::events_in().receive_waiting_for_event(
		GAME_SETTINGS_RESPONSE,
		vangers::legacy::main_socket(),
		1
	);
	if (received != GAME_SETTINGS_RESPONSE) {
		network_log_printf(
			"GAME_CONFIG",
			"result=no_response received=%s",
			network_event_name(received)
		);
		return true;
	}

	const unsigned int size = vangers::legacy::events_in().current_body_size();
	std::vector<std::uint8_t> payload(size);
	if (size != 0) {
		vangers::legacy::events_in().read(payload.data(), size);
	}
	vangers::legacy::events_in().ignore_event();

	vangers::network::NetworkGameSettings server_config;
	std::string error;
	if (!vangers::network::ParseNetworkGameSettings(
			payload.data(),
			payload.size(),
			&server_config,
			&error
		)) {
		network_log_printf(
			"GAME_CONFIG",
			"result=invalid error=%s",
			error.c_str()
		);
		active_game_settings_valid = false;
		return false;
	}

	const vangers::network::NetworkGameSettings local_config =
		BuildLocalNetworkGameSettingsForServer(server_config);
	if (local_config.mode_name.empty() || !vangers::network::SameNetworkGameSettings(
											server_config, local_config
										)) {
		const std::string difference =
			vangers::network::DescribeNetworkGameSettingsDifference(
				local_config, server_config
			);
		if (local_config.mode_name.empty()) {
			network_log_printf(
				"GAME_CONFIG",
				"result=incompatible_config mode=%s detail=%s",
				server_config.mode_name.c_str(),
				difference.c_str()
			);
			network_last_connect_error =
				"The server uses an incompatible game configuration. Check the mod versions.";
		} else if (local_config.mode_name != server_config.mode_name) {
			network_log_printf(
				"GAME_CONFIG",
				"result=missing_mode mode=%s local_mode=%s detail=%s",
				server_config.mode_name.c_str(),
				local_config.mode_name.c_str(),
				difference.c_str()
			);
			network_last_connect_error =
				"The server uses a game mode that is not installed. Install the same mods.";
		} else if (server_config.mod_schema_hash != local_config.mod_schema_hash ||
				   server_config.behavior_hash != local_config.behavior_hash) {
			network_log_printf(
				"GAME_CONFIG",
				"result=mismatch server_schema=%llu local_schema=%llu "
				"server_behavior=%llu local_behavior=%llu mode=%s detail=%s",
				static_cast<unsigned long long>(server_config.mod_schema_hash),
				static_cast<unsigned long long>(local_config.mod_schema_hash),
				static_cast<unsigned long long>(server_config.behavior_hash),
				static_cast<unsigned long long>(local_config.behavior_hash),
				server_config.mode_name.c_str(),
				difference.c_str()
			);
			network_last_connect_error =
				"The server uses different mod versions: " + difference +
				". Install the same mods.";
		} else {
			network_log_printf(
				"GAME_CONFIG",
				"result=mismatch server_hash=%llu local_hash=%llu mode=%s detail=%s",
				static_cast<unsigned long long>(server_config.rules_hash),
				static_cast<unsigned long long>(local_config.rules_hash),
				server_config.mode_name.c_str(),
				difference.c_str()
			);
			network_last_connect_error =
				"The server uses a different game configuration: " + difference +
				". Check the mod versions.";
		}
		active_game_settings_valid = false;
		return false;
	}
	active_game_settings = server_config;
	active_game_settings_valid = true;
	// Keep the displayed/selected mode in sync with the server. Base modes
	// clear a stale mod override from an earlier server-browser session.
	selected_mod_game_mode =
		server_config.mode_name.find(':') != std::string::npos
			? server_config.mode_name
			: std::string();
	network_log_printf(
		"GAME_CONFIG",
		"result=matched hash=%llu mode=%s settings=%d slots=%d",
		static_cast<unsigned long long>(local_config.rules_hash),
		local_config.mode_name.c_str(),
		static_cast<int>(local_config.settings_values.size()),
		static_cast<int>(local_config.slots.size())
	);
	return true;
}

static vangers::network::NetworkObjectTypeRegistry BuildLocalNetworkObjectTypes() {
	vangers::network::NetworkObjectTypeRegistry registry;
#ifdef VANGERS_SCRIPTING
	if (auto *session = uvsLiveScriptingSession()) {
		std::set<std::string> added;
		auto add_records = [&](const vangers::script::TypeRegistry &source) {
			for (const vangers::script::TypeRecord &record : source.Records()) {
				if (record.source_mod == "base" ||
					!vangers::script::IsLuaTypeCategory(record.category) ||
					record.version > 0xffffu || !added.insert(record.name).second) {
					continue;
				}
				vangers::network::NetworkObjectType type;
				type.name = record.name;
				type.version = static_cast<std::uint16_t>(record.version);
				type.visible_to =
					static_cast<vangers::network::NetworkObjectVisibility>(record.visible_to);
				type.team = record.team;
				type.properties.reserve(record.properties_schema.size());
				for (const vangers::script::ObjectPropertySchema &schema :
					 record.properties_schema) {
					vangers::network::NetworkObjectPropertySchema property;
					property.name = schema.name;
					switch (schema.type) {
					case vangers::script::ObjectPropertyType::Int:
						property.type = vangers::network::NetworkObjectPropertyType::Int;
						break;
					case vangers::script::ObjectPropertyType::Bool:
						property.type = vangers::network::NetworkObjectPropertyType::Bool;
						break;
					case vangers::script::ObjectPropertyType::Text:
						property.type = vangers::network::NetworkObjectPropertyType::Text;
						break;
					}
					property.min_value = schema.min_value;
					property.max_value = schema.max_value;
					property.max_text_bytes =
						static_cast<std::uint16_t>(schema.max_text_bytes);
					property.required = schema.required;
					property.opaque = schema.opaque;
					type.properties.push_back(std::move(property));
				}
				type.content_hash =
					vangers::network::ComputeNetworkObjectTypeContentHash(type);
				registry.types.push_back(std::move(type));
			}
		};
		add_records(session->Data().Types());
		add_records(session->ModTypes());
	}
#endif
	vangers::network::SealNetworkObjectTypes(&registry);
	return registry;
}

static bool SendNetworkObjectTypes(int game_id) {
	const vangers::network::NetworkObjectTypeRegistry registry =
		BuildLocalNetworkObjectTypes();
	if (!server_supports_entities) {
		if (!registry.types.empty()) {
			network_last_connect_error =
				"The server does not support mod entities. Disable the mod or use a "
				"compatible server.";
			network_log_printf(
				"OBJECT_TYPES",
				"result=server_unsupported types=%d",
				static_cast<int>(registry.types.size())
			);
			return false;
		}
		return true;
	}

	std::vector<std::uint8_t> payload;
	const std::uint32_t game = static_cast<std::uint32_t>(game_id);
	for (int i = 0; i < 4; ++i) {
		payload.push_back(static_cast<std::uint8_t>((game >> (i * 8)) & 0xff));
	}
	const std::vector<std::uint8_t> encoded =
		vangers::network::SerializeNetworkObjectTypes(registry);
	if (encoded.empty() && !registry.types.empty()) {
		network_last_connect_error = "Unable to encode the local entity type registry.";
		network_log_printf("OBJECT_TYPES", "result=encode_failed");
		return false;
	}
	payload.insert(payload.end(), encoded.begin(), encoded.end());

	vangers::legacy::events_out().begin_event(OBJECT_TYPES);
	if (!payload.empty()) {
		vangers::legacy::events_out().write(payload.data(), static_cast<unsigned int>(payload.size()));
	}
	vangers::legacy::events_out().end_body();
	vangers::legacy::events_out().send(1);

	const int received = vangers::legacy::events_in().receive_waiting_for_event(
		OBJECT_TYPES_ACK,
		vangers::legacy::main_socket(),
		1
	);
	if (received != OBJECT_TYPES_ACK) {
		network_last_connect_error =
			"The server did not confirm the entity type registry.";
		network_log_printf(
			"OBJECT_TYPES",
			"result=no_ack received=%s",
			network_event_name(received)
		);
		return false;
	}

	const unsigned int size = vangers::legacy::events_in().current_body_size();
	std::vector<std::uint8_t> ack_data(size);
	if (size != 0) {
		vangers::legacy::events_in().read(ack_data.data(), size);
	}
	vangers::legacy::events_in().ignore_event();

	vangers::network::NetworkObjectTypeAck ack;
	std::string error;
	if (!vangers::network::ParseNetworkObjectTypeAck(
			ack_data.data(),
			ack_data.size(),
			&ack,
			&error
		)) {
		network_last_connect_error = "The server sent an invalid entity type reply.";
		network_log_printf("OBJECT_TYPES", "result=invalid_ack error=%s", error.c_str());
		return false;
	}
	network_log_printf(
		"OBJECT_TYPES",
		"result=%s count=%d hash=%llu",
		ack.status == 1 ? "accepted" : "rejected",
		static_cast<int>(ack.count),
		static_cast<unsigned long long>(ack.hash)
	);
	if (ack.status != 1) {
		network_last_connect_error =
			"The server uses a different entity type registry. Install the same mods.";
		return false;
	}
	return true;
}

namespace {

bool network_game_is_host = false;
std::uint32_t entity_client_seq = 0;

bool SendEntityCreate(const vangers::network::NetworkObjectCreateRequest &request);
bool SendEntityUpdate(const vangers::network::NetworkObjectUpdateRequest &request);
bool SendEntityDelete(const vangers::network::NetworkObjectId &id);

class NetworkGameModeBackend final : public vangers::network::GameModeObjectBackend {
  public:
	explicit NetworkGameModeBackend(vangers::network::NetworkObjectStore &objects)
		: objects_(objects) {}

	const vangers::network::NetworkObjectStore &Objects() const {
		return objects_;
	}

	std::uint32_t NextClientSequence() override {
		return ++entity_client_seq;
	}

	bool ResolveType(
		const std::string &name,
		std::uint16_t *symbol,
		std::uint16_t *version
	) override {
		if (symbol == nullptr || version == nullptr) {
			return false;
		}
		const vangers::network::NetworkObjectTypeRegistry registry =
			BuildLocalNetworkObjectTypes();
		const std::uint16_t found =
			vangers::network::NetworkObjectTypeSymbol(registry, name);
		if (found == 0xffff) {
			return false;
		}
		*symbol = found;
		*version = registry.types[found].version;
		return true;
	}

	bool CreateObject(const vangers::network::NetworkObjectCreateRequest &request) override {
		return SendEntityCreate(request);
	}

	bool UpdateObject(const vangers::network::NetworkObjectUpdateRequest &request) override {
		const vangers::network::NetworkObjectRecord *record =
			objects_.Find(request.id.ToU64());
		if (record == nullptr) {
			return false;
		}
		const vangers::network::NetworkObjectTypeRegistry registry =
			BuildLocalNetworkObjectTypes();
		if (record->type_symbol >= registry.types.size()) {
			return false;
		}
		const vangers::network::NetworkObjectType &type =
			registry.types[record->type_symbol];
		if (type.version != record->type_version) {
			return false;
		}
		std::string state_error;
		if (!vangers::network::ValidateNetworkObjectProperties(type, request.properties, &state_error)) {
			network_log_printf(
				"OBJECT_UPDATE",
				"result=state_invalid type=%s error=%s",
				type.name.c_str(),
				state_error.c_str()
			);
			return false;
		}
		return SendEntityUpdate(request);
	}

	const vangers::network::NetworkObjectRecord *FindObject(std::uint64_t id) const override {
		return objects_.Find(id);
	}

	std::vector<vangers::network::NetworkObjectRecord> Snapshot(std::uint16_t world) const override {
		return objects_.Snapshot(world);
	}

	std::vector<vangers::network::NetworkObjectRecord> SnapshotAll() const override {
		return objects_.All();
	}

	std::uint64_t Now() const override {
		return SDL_GetTicks();
	}

	void Log(const char *event, const std::string &message) override {
		network_log_printf(event, "%s", message.c_str());
	}

  private:
	vangers::network::NetworkObjectStore &objects_;
};

NetworkGameModeBackend network_game_mode_backend(
	vangers::legacy::runtime().network_session.objects
);
vangers::network::GameModeRuntime game_mode_runtime;

#ifdef VANGERS_SCRIPTING
// Local view intents of a Lua mode. Durable gameplay data
// still lives in replicated entities; this bridge only feeds the legacy
// compass/finish/spawn hooks.
class LiveGameModeBridge final: public vangers::script::LiveModeSink {
  public:
	void Finish(const std::string &reason) override {
		finish_requested = true;
		finish_reason = reason;
	}

	void SetCompass(int x, int y, int world) override {
		compass_valid = true;
		compass_x = x;
		compass_y = y;
		compass_z = 0;
		compass_world = world;
	}

	void SetSpawn(int x, int y) override {
		spawn_valid = true;
		spawn_x = x;
		spawn_y = y;
	}

	void Message(const std::string &text) override {
		uvsLiveShowWorldMessage(text.c_str());
	}

	void Reset() {
		*this = LiveGameModeBridge{};
	}

	bool finish_requested = false;
	std::string finish_reason;
	bool compass_valid = false;
	int compass_x = 0;
	int compass_y = 0;
	int compass_z = 0;
	int compass_world = -1;
	bool spawn_valid = false;
	int spawn_x = 0;
	int spawn_y = 0;
	bool pass_initialized = false;
	int last_passed = 0;
	bool pass_effect_valid = false;
	int pass_effect_x = 0;
	int pass_effect_y = 0;
};

LiveGameModeBridge live_game_mode_bridge;

struct LuaModeObjectSymbols {
	std::uint16_t checkpoint = 0xffff;
	std::uint16_t progress = 0xffff;
};

LuaModeObjectSymbols ResolveLuaModeObjectSymbols(
	const vangers::script::GameModeDefinition &mode
) {
	LuaModeObjectSymbols symbols;
	const vangers::network::NetworkObjectTypeRegistry registry =
		BuildLocalNetworkObjectTypes();
	for (const vangers::script::GameModeObjectSlot &slot : mode.object_slots) {
		const std::uint16_t symbol =
			vangers::network::NetworkObjectTypeSymbol(registry, slot.object_type);
		if (slot.slot == "checkpoint" || slot.slot == mode.checkpoint_slot) {
			symbols.checkpoint = symbol;
		} else if (slot.slot == mode.progress_slot) {
			symbols.progress = symbol;
		}
	}
	if (symbols.checkpoint == 0xffffu && !mode.checkpoint_object_type.empty()) {
		symbols.checkpoint = vangers::network::NetworkObjectTypeSymbol(
			registry, mode.checkpoint_object_type
		);
	}
	return symbols;
}

int LuaModeCheckpointSettingTotal(const vangers::script::GameModeDefinition &mode) {
	for (const vangers::network::NetworkGameSettingValue &field :
		 active_game_settings.settings_values) {
		if (field.name == "checkpoints_number" && field.type == 1) {
			return static_cast<int>(field.int_value);
		}
	}
	for (const vangers::script::GameModeSetting &setting : mode.settings) {
		if (setting.name == "checkpoints_number") {
			return static_cast<int>(setting.int_value);
		}
	}
	return 0;
}

struct LuaModeProgressSnapshot {
	vangers::network::LuaModeCheckpointState state;
	LuaModeObjectSymbols symbols;
};

LuaModeProgressSnapshot QueryLuaModeProgress(
	const vangers::script::GameModeDefinition &mode,
	int station,
	const vangers::network::NetworkObjectStore &objects
) {
	LuaModeProgressSnapshot result;
	result.symbols = ResolveLuaModeObjectSymbols(mode);
	const std::vector<vangers::network::NetworkObjectRecord> records = objects.All();
	result.state = vangers::network::ReadLuaModeCheckpointState(
		records,
		mode.name,
		mode.progress_field,
		result.symbols.checkpoint,
		result.symbols.progress,
		LuaModeCheckpointSettingTotal(mode),
		station
	);
	return result;
}

bool FindLuaModeCheckpointPoint(
	const vangers::script::GameModeDefinition &mode,
	const LuaModeObjectSymbols &symbols,
	int checkpoint_index,
	int *x,
	int *y,
	const vangers::network::NetworkObjectStore &objects
) {
	const std::vector<vangers::network::NetworkObjectRecord> records = objects.All();
	return vangers::network::FindLuaModeCheckpointCoordinates(
		records,
		mode.name,
		symbols.checkpoint,
		checkpoint_index,
		x,
		y
	);
}

bool CheckLuaModePass(
	const vangers::script::GameModeDefinition &mode,
	int x,
	int y,
	const vangers::network::NetworkObjectStore &objects
) {
	const LuaModeProgressSnapshot snapshot =
		QueryLuaModeProgress(mode, vangers::legacy::global_station(), objects);
	if (!snapshot.state.has_progress) {
		live_game_mode_bridge.pass_initialized = false;
		live_game_mode_bridge.last_passed = 0;
		return false;
	}
	int passed = snapshot.state.passed;
	const bool chain_finish_pending =
		live_game_mode_bridge.finish_requested &&
		live_game_mode_bridge.finish_reason == "chain_complete";
	if (chain_finish_pending && snapshot.state.total > passed) {
		passed = snapshot.state.total;
	}
	if (!live_game_mode_bridge.pass_initialized) {
		live_game_mode_bridge.pass_initialized = true;
		live_game_mode_bridge.last_passed = passed;
		return false;
	}
	if (passed <= live_game_mode_bridge.last_passed) {
		if (passed < live_game_mode_bridge.last_passed) {
			live_game_mode_bridge.last_passed = passed;
		}
		return false;
	}
	const int passed_index = live_game_mode_bridge.last_passed;
	live_game_mode_bridge.last_passed = passed;
	live_game_mode_bridge.pass_effect_valid = true;
	live_game_mode_bridge.pass_effect_x = x;
	live_game_mode_bridge.pass_effect_y = y;
	int checkpoint_x = x;
	int checkpoint_y = y;
	if (FindLuaModeCheckpointPoint(
			mode,
			snapshot.symbols,
			passed_index,
			&checkpoint_x,
			&checkpoint_y,
			objects
		)) {
		live_game_mode_bridge.pass_effect_x = checkpoint_x;
		live_game_mode_bridge.pass_effect_y = checkpoint_y;
	}
	return true;
}
#endif

vangers::network::GameModeRuntimeContext BuildGameModeRuntimeContext(
	const vangers::script::GameModeDefinition *mode
) {
	vangers::network::GameModeRuntimeContext context;
	context.mode = mode;
	context.network_active = vangers::legacy::network_on() != 0;
	context.is_host = network_game_is_host;
	context.world = vangers::legacy::current_world();
	context.local_station = vangers::legacy::global_station();
	context.map_size_x = static_cast<int>(map_size_x);
	context.map_size_y = static_cast<int>(map_size_y);
	context.has_local_player = vangers::legacy::my_player_data() != nullptr;
	if (vangers::legacy::my_player_data() != nullptr) {
		context.local_x = vangers::legacy::my_player_data()->x;
		context.local_y = vangers::legacy::my_player_data()->y;
	}
	return context;
}

void ResetNetworkGameModeRuntime() {
	active_game_settings = vangers::network::NetworkGameSettings{};
	active_game_settings_valid = false;
	network_game_is_host = false;
	entity_client_seq = 0;
	game_mode_runtime.Reset();
#ifdef VANGERS_SCRIPTING
	live_game_mode_bridge.Reset();
#endif
}

const vangers::script::GameModeDefinition *ModeForActiveConfig() {
#ifdef VANGERS_SCRIPTING
	if (!active_game_settings_valid) {
		return nullptr;
	}
	auto *session = uvsLiveScriptingSession();
	if (session == nullptr) {
		return nullptr;
	}
	return FindNetworkGameMode(active_game_settings.mode_name);
#else
	return nullptr;
#endif
}

bool IsLuaMode(const vangers::script::GameModeDefinition *mode) {
	return mode != nullptr && (mode->kind == "lua" || mode->kind == "scripted");
}

} // namespace

int NetworkGameModeCheckpointCount() {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
#ifdef VANGERS_SCRIPTING
		return QueryLuaModeProgress(
				   *mode,
				   vangers::legacy::global_station(),
				   network_game_mode_backend.Objects()
		)
			.state.total;
#else
		return 0;
#endif
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	return game_mode_runtime.CheckpointCount(context);
}

bool NetworkGameModeActive() {
	return ModeForActiveConfig() != nullptr;
}

const char *NetworkGameModeStartMessage() {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	return mode != nullptr ? mode->view.start_message.c_str() : "";
}

const vangers::script::GameModeView *NetworkGameModeView() {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	return mode != nullptr ? &mode->view : nullptr;
}

bool NetworkGameModePollFinish(int *passed_checkpoints) {
	if (passed_checkpoints != nullptr) {
		*passed_checkpoints = 0;
	}
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
#ifdef VANGERS_SCRIPTING
		if (!live_game_mode_bridge.finish_requested) {
			return false;
		}
		live_game_mode_bridge.finish_requested = false;
		if (passed_checkpoints != nullptr) {
			const LuaModeProgressSnapshot snapshot = QueryLuaModeProgress(
				*mode,
				vangers::legacy::global_station(),
				network_game_mode_backend.Objects()
			);
			int passed = snapshot.state.has_progress ? snapshot.state.passed : 0;
			if (live_game_mode_bridge.finish_reason == "chain_complete") {
				passed = snapshot.state.total > 0 ? snapshot.state.total : passed;
			}
			*passed_checkpoints = passed;
		}
		network_log_printf(
			"GAME_MODE",
			"result=lua_finish reason=%s",
			live_game_mode_bridge.finish_reason.c_str()
		);
		return true;
#else
		return false;
#endif
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	vangers::network::GameModeFinishEvent event;
	if (!game_mode_runtime.PollFinish(network_game_mode_backend, context, &event)) {
		return false;
	}
	if (passed_checkpoints != nullptr) {
		*passed_checkpoints = event.passed_checkpoints;
	}
	return true;
}

// Returns 1 with the expected checkpoint target, 0 when the mode is finished,
// and -1 when the active mode has no checkpoint chain yet. The legacy
// Passembloss compass reads the target from GloryPlaceData; keeping the lookup
// here lets the UI-side code stay independent of the iscreen headers.
int NetworkGameModeCompassTarget(
	int *x,
	int *y,
	int *z,
	int *order_index,
	int *order_count,
	int *world
) {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
#ifdef VANGERS_SCRIPTING
		if (!live_game_mode_bridge.compass_valid) {
			return -1;
		}
		if (x != nullptr) {
			*x = live_game_mode_bridge.compass_x;
		}
		if (y != nullptr) {
			*y = live_game_mode_bridge.compass_y;
		}
		if (z != nullptr) {
			*z = live_game_mode_bridge.compass_z;
		}
		if (order_index != nullptr) {
			*order_index = 0;
		}
		if (order_count != nullptr) {
			*order_count = 1;
		}
		if (world != nullptr) {
			*world = live_game_mode_bridge.compass_world;
		}
		return 1;
#else
		return -1;
#endif
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	return game_mode_runtime.CompassTarget(
		network_game_mode_backend,
		context,
		x,
		y,
		z,
		order_index,
		order_count,
		world
	);
}

namespace {

bool SendEntityCreate(const vangers::network::NetworkObjectCreateRequest &request) {
	const vangers::network::NetworkObjectTypeRegistry registry =
		BuildLocalNetworkObjectTypes();
	if (request.type_symbol >= registry.types.size()) {
		network_log_printf(
			"OBJECT_CREATE", "result=unknown_type symbol=%d", static_cast<int>(request.type_symbol)
		);
		return false;
	}
	const vangers::network::NetworkObjectType &type = registry.types[request.type_symbol];
	if (type.version != request.type_version) {
		network_log_printf(
			"OBJECT_CREATE",
			"result=type_version type=%s expected=%d actual=%d",
			type.name.c_str(),
			static_cast<int>(type.version),
			static_cast<int>(request.type_version)
		);
		return false;
	}
	std::string state_error;
	if (!vangers::network::ValidateNetworkObjectProperties(type, request.properties, &state_error)) {
		network_log_printf(
			"OBJECT_CREATE",
			"result=state_invalid type=%s error=%s",
			type.name.c_str(),
			state_error.c_str()
		);
		return false;
	}
	const std::vector<std::uint8_t> payload =
		vangers::network::SerializeNetworkObjectCreate(request);
	if (payload.empty()) {
		return false;
	}
	vangers::legacy::events_out().begin_event(OBJECT_CREATE);
	vangers::legacy::events_out().write(payload.data(), static_cast<unsigned int>(payload.size()));
	vangers::legacy::events_out().end_body();
	vangers::legacy::events_out().send(1);
	return true;
}

bool SendEntityUpdate(const vangers::network::NetworkObjectUpdateRequest &request) {
	const std::vector<std::uint8_t> payload =
		vangers::network::SerializeNetworkObjectUpdate(request);
	if (payload.empty()) {
		return false;
	}
	vangers::legacy::events_out().begin_event(OBJECT_UPDATE);
	vangers::legacy::events_out().write(payload.data(), static_cast<unsigned int>(payload.size()));
	vangers::legacy::events_out().end_body();
	vangers::legacy::events_out().send(1);
	return true;
}

bool SendEntityDelete(const vangers::network::NetworkObjectId &id) {
	vangers::network::NetworkObjectDeleteRequest request;
	request.id = id;
	const std::vector<std::uint8_t> payload =
		vangers::network::SerializeNetworkObjectDelete(request);
	if (payload.empty()) {
		return false;
	}
	vangers::legacy::events_out().begin_event(OBJECT_DELETE);
	vangers::legacy::events_out().write(payload.data(), static_cast<unsigned int>(payload.size()));
	vangers::legacy::events_out().end_body();
	vangers::legacy::events_out().send(1);
	return true;
}

} // namespace

#ifdef VANGERS_SCRIPTING

namespace {

enum class LiveObjectOperation {
	Create,
	Update,
	Delete,
};

std::string NetworkPropertyText(
	const std::vector<vangers::network::NetworkObjectProperty> &state,
	const std::string &name
) {
	for (const vangers::network::NetworkObjectProperty &field : state) {
		if (field.name == name) {
			return field.type == 3 ? field.text_value : std::string();
		}
	}
	return {};
}

vangers::network::NetworkObjectProperty ToWireProperty(
	const vangers::script::LiveNetworkProperty &field
) {
	vangers::network::NetworkObjectProperty result;
	result.name = field.name;
	switch (field.type) {
	case vangers::script::LiveNetworkPropertyType::Bool:
		result.type = 2;
		result.int_value = field.int_value != 0 ? 1 : 0;
		break;
	case vangers::script::LiveNetworkPropertyType::Text:
		result.type = 3;
		result.text_value = field.text_value;
		break;
	default:
		result.type = 1;
		result.int_value = field.int_value;
		break;
	}
	return result;
}

vangers::script::LiveNetworkProperty ToLiveProperty(
	const vangers::network::NetworkObjectProperty &field
) {
	vangers::script::LiveNetworkProperty result;
	result.name = field.name;
	if (field.type == 2) {
		result.type = vangers::script::LiveNetworkPropertyType::Bool;
		result.int_value = field.int_value != 0 ? 1 : 0;
	} else if (field.type == 3) {
		result.type = vangers::script::LiveNetworkPropertyType::Text;
		result.text_value = field.text_value;
	} else {
		result.type = vangers::script::LiveNetworkPropertyType::Int;
		result.int_value = field.int_value;
	}
	return result;
}

bool MakeLiveEntity(
	const vangers::network::NetworkObjectRecord &record,
	const vangers::network::NetworkObjectTypeRegistry &registry,
	vangers::script::LiveNetworkObject *entity
) {
	if (entity == nullptr || record.type_symbol >= registry.types.size()) {
		return false;
	}
	entity->id = record.id.ToU64();
	entity->object_type = registry.types[record.type_symbol].name;
	entity->type_version = record.type_version;
	entity->owner = record.owner;
	entity->world = record.world;
	entity->x = record.x;
	entity->y = record.y;
	entity->radius = record.radius;
	entity->revision = record.revision;
	entity->client_seq = record.client_seq;
	entity->visible_to = vangers::network::NetworkObjectVisibilityName(record.visible_to);
	entity->team = record.team;
	entity->properties.clear();
	for (const vangers::network::NetworkObjectProperty &field : record.properties) {
		entity->properties.push_back(ToLiveProperty(field));
	}
	return true;
}

std::vector<vangers::network::NetworkObjectProperty> MergeLiveProperties(
	const std::vector<vangers::network::NetworkObjectProperty> &stored,
	const std::vector<vangers::script::LiveNetworkProperty> &overrides
) {
	std::vector<vangers::network::NetworkObjectProperty> merged = stored;
	for (const vangers::script::LiveNetworkProperty &field : overrides) {
		bool replaced = false;
		for (vangers::network::NetworkObjectProperty &existing : merged) {
			if (existing.name == field.name) {
				existing = ToWireProperty(field);
				replaced = true;
				break;
			}
		}
		if (!replaced) {
			merged.push_back(ToWireProperty(field));
		}
	}
	return merged;
}

bool AuthorizeLiveSlot(
	const vangers::script::GameModeDefinition &mode,
	const std::string &slot,
	LiveObjectOperation operation,
	std::uint8_t owner
) {
	vangers::script::GameModeAccess authority = mode.default_access;
	for (const vangers::script::GameModeAccessRule &rule : mode.slot_rules) {
		if (rule.slot != slot) {
			continue;
		}
		if (operation == LiveObjectOperation::Create) {
			authority = rule.create;
		} else if (operation == LiveObjectOperation::Update) {
			authority = rule.update;
		} else {
			authority = rule.remove;
		}
		break;
	}
	switch (authority) {
	case vangers::script::GameModeAccess::Host:
		return network_game_is_host;
	case vangers::script::GameModeAccess::Owner:
		return operation == LiveObjectOperation::Create ||
			   owner == static_cast<std::uint8_t>(vangers::legacy::global_station());
	case vangers::script::GameModeAccess::Everyone:
	default:
		return true;
	}
}

bool AuthorizeLiveObject(
	const std::string &stored_slot,
	const std::string &incoming_slot,
	LiveObjectOperation operation,
	std::uint8_t owner,
	std::string *error
) {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (mode == nullptr) {
		return true;
	}
	const std::string &slot =
		operation == LiveObjectOperation::Create ? incoming_slot : stored_slot;
	if (!AuthorizeLiveSlot(*mode, slot, operation, owner)) {
		if (error != nullptr) {
			*error = "access denied for slot `" + slot + "`";
		}
		return false;
	}
	if (operation == LiveObjectOperation::Update && incoming_slot != stored_slot &&
		!AuthorizeLiveSlot(*mode, incoming_slot, operation, owner)) {
		if (error != nullptr) {
			*error = "access denied for slot `" + incoming_slot + "`";
		}
		return false;
	}
	return true;
}

bool AuthorizeLiveObjectAccess(
	const vangers::script::GameModeDefinition &mode,
	const std::string &type_name,
	LiveObjectOperation operation,
	std::uint8_t owner,
	std::string *error
) {
	if (mode.object_slots.empty()) {
		return true;
	}
	vangers::network::NetworkGameOperation game_operation =
		vangers::network::NetworkGameOperation::Delete;
	if (operation == LiveObjectOperation::Create) {
		game_operation = vangers::network::NetworkGameOperation::Create;
	} else if (operation == LiveObjectOperation::Update) {
		game_operation = vangers::network::NetworkGameOperation::Update;
	}
	const bool owner_match = owner == static_cast<std::uint8_t>(vangers::legacy::global_station());
	if (vangers::network::NetworkGameSettingsAllows(
			active_game_settings,
			type_name,
			game_operation,
			network_game_is_host,
			owner_match
		)) {
		return true;
	}
	if (error != nullptr) {
		*error = "not_authorized: access denied for `" + type_name + "`";
	}
	return false;
}

class LiveNetworkBridge final: public vangers::script::LiveNetworkSink {
  public:
	explicit LiveNetworkBridge(vangers::network::NetworkObjectStore &objects)
		: objects_(objects) {}

	std::uint32_t NextClientSequence() override {
		return network_game_mode_backend.NextClientSequence();
	}

	int LocalStation() const override {
		return vangers::legacy::global_station();
	}

	int LocalWorld() const override {
		return vangers::legacy::current_world();
	}

	int MapSizeX() const override {
		return static_cast<int>(map_size_x);
	}

	int MapSizeY() const override {
		return static_cast<int>(map_size_y);
	}

	std::vector<vangers::script::LiveNetworkObject> Objects() override {
		const vangers::network::NetworkObjectTypeRegistry registry =
			BuildLocalNetworkObjectTypes();
		std::vector<vangers::script::LiveNetworkObject> result;
		for (const vangers::network::NetworkObjectRecord &record : objects_.All()) {
			vangers::script::LiveNetworkObject entity;
			if (MakeLiveEntity(record, registry, &entity)) {
				result.push_back(std::move(entity));
			}
		}
		return result;
	}

	bool SubmitCreate(
		const vangers::script::LiveNetworkCreateRequest &request,
		std::string *error
	) override {
		const vangers::network::NetworkObjectTypeRegistry registry =
			BuildLocalNetworkObjectTypes();
		const std::uint16_t symbol =
			vangers::network::NetworkObjectTypeSymbol(registry, request.object_type);
		if (symbol == 0xffff) {
			if (error != nullptr) {
				*error = "unknown entity type `" + request.object_type + "`";
			}
			return false;
		}
		const vangers::network::NetworkObjectType &type = registry.types[symbol];
		if (request.type_version != 0 && request.type_version != type.version) {
			if (error != nullptr) {
				*error = "entity type version mismatch";
			}
			return false;
		}
		vangers::network::NetworkObjectCreateRequest wire;
		wire.client_seq = request.client_seq != 0
							  ? request.client_seq
							  : network_game_mode_backend.NextClientSequence();
		wire.type_symbol = symbol;
		wire.type_version = type.version;
		wire.world = request.world >= 0 ? static_cast<std::uint16_t>(request.world)
										: static_cast<std::uint16_t>(vangers::legacy::current_world());
		wire.x = request.x;
		wire.y = request.y;
		wire.radius = request.radius;
		if (!vangers::network::ParseNetworkObjectVisibility(
				request.visible_to, &wire.visible_to
			)) {
			if (error != nullptr) {
				*error = "visible_to must be same_world, owner, team or everyone";
			}
			return false;
		}
		wire.team = request.team;
		if (wire.team < -1 || wire.team > 255) {
			if (error != nullptr) {
				*error = "team must be 0..255";
			}
			return false;
		}
		for (const vangers::script::LiveNetworkProperty &field : request.properties) {
			wire.properties.push_back(ToWireProperty(field));
		}
		const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
		if (mode != nullptr && !mode->object_slots.empty()) {
			if (!AuthorizeLiveObjectAccess(
					*mode,
					type.name,
					LiveObjectOperation::Create,
					static_cast<std::uint8_t>(vangers::legacy::global_station()),
					error
				)) {
				return false;
			}
		} else {
			const std::string slot = NetworkPropertyText(
				wire.properties,
				mode != nullptr ? mode->slot_field : std::string("slot")
			);
			if (!AuthorizeLiveObject("", slot, LiveObjectOperation::Create, 0, error)) {
				return false;
			}
		}
		if (!vangers::network::ValidateNetworkObjectProperties(type, wire.properties, error)) {
			return false;
		}
		return SendEntityCreate(wire);
	}

	bool SubmitUpdate(
		const vangers::script::LiveNetworkUpdateRequest &request,
		std::string *error
	) override {
		const vangers::network::NetworkObjectRecord *record = objects_.Find(request.id);
		if (record == nullptr) {
			if (error != nullptr) {
				*error = "entity not found";
			}
			return false;
		}
		const vangers::network::NetworkObjectTypeRegistry registry =
			BuildLocalNetworkObjectTypes();
		if (record->type_symbol >= registry.types.size()) {
			if (error != nullptr) {
				*error = "entity type is not installed";
			}
			return false;
		}
		const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
		const std::vector<vangers::network::NetworkObjectProperty> merged =
			MergeLiveProperties(record->properties, request.properties);
		if (mode != nullptr && !mode->object_slots.empty()) {
			if (!AuthorizeLiveObjectAccess(
					*mode,
					registry.types[record->type_symbol].name,
					LiveObjectOperation::Update,
					record->owner,
					error
				)) {
				return false;
			}
		} else {
			const std::string slot_field = mode != nullptr ? mode->slot_field : "slot";
			const std::string stored_slot = NetworkPropertyText(record->properties, slot_field);
			const std::string incoming_slot = NetworkPropertyText(merged, slot_field);
			if (!AuthorizeLiveObject(
					stored_slot,
					incoming_slot,
					LiveObjectOperation::Update,
					record->owner,
					error
				)) {
				return false;
			}
		}
		vangers::network::NetworkObjectUpdateRequest wire;
		wire.id = record->id;
		wire.revision = request.revision != 0 ? request.revision : record->revision;
		wire.x = request.has_position ? request.x : record->x;
		wire.y = request.has_position ? request.y : record->y;
		wire.radius = request.has_radius ? request.radius : record->radius;
		wire.visible_to = record->visible_to;
		if (request.has_visible_to &&
			!vangers::network::ParseNetworkObjectVisibility(
				request.visible_to, &wire.visible_to
			)) {
			if (error != nullptr) {
				*error = "visible_to must be same_world, owner, team or everyone";
			}
			return false;
		}
		wire.team = request.has_team ? request.team : record->team;
		if (wire.team < -1 || wire.team > 255) {
			if (error != nullptr) {
				*error = "team must be 0..255";
			}
			return false;
		}
		wire.properties = merged;
		if (!vangers::network::ValidateNetworkObjectProperties(
				registry.types[record->type_symbol], wire.properties, error
			)) {
			return false;
		}
		return SendEntityUpdate(wire);
	}

	bool SubmitDelete(std::uint64_t id, std::string *error) override {
		const vangers::network::NetworkObjectRecord *record = objects_.Find(id);
		if (record == nullptr) {
			if (error != nullptr) {
				*error = "entity not found";
			}
			return false;
		}
		const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
		if (mode != nullptr && !mode->object_slots.empty()) {
			const vangers::network::NetworkObjectTypeRegistry registry =
				BuildLocalNetworkObjectTypes();
			if (record->type_symbol >= registry.types.size() ||
				!AuthorizeLiveObjectAccess(
					*mode,
					registry.types[record->type_symbol].name,
					LiveObjectOperation::Delete,
					record->owner,
					error
				)) {
				if (record->type_symbol >= registry.types.size() && error != nullptr) {
					*error = "entity type is not installed";
				}
				return false;
			}
		} else {
			const std::string slot = NetworkPropertyText(
				record->properties, mode != nullptr ? mode->slot_field : std::string("slot")
			);
			if (!AuthorizeLiveObject(
					slot, slot, LiveObjectOperation::Delete, record->owner, error
				)) {
				return false;
			}
		}
		return SendEntityDelete(record->id);
	}

	bool SubmitAction(
		const vangers::script::LiveNetworkAction &action,
		std::string *error
	) override {
		if (action.action == "chat") {
			if (!vangers::legacy::network_on() || vangers::legacy::global_station() <= 0) {
				if (error != nullptr) {
					*error = "network is not connected";
				}
				return false;
			}
			if (action.payload.empty() || action.payload.size() > 256 ||
				action.payload.find('\0') != std::string::npos) {
				if (error != nullptr) {
					*error = "chat payload must be 1..256 bytes without NUL";
				}
				return false;
			}
			std::vector<char> message(action.payload.begin(), action.payload.end());
			message.push_back('\0');
			message_dispatcher.send(message.data(), MESSAGE_FOR_ALL, 0);
			return true;
		}
		if (error != nullptr) {
			*error = "network action `" + action.action + "` is not supported by this protocol";
		}
		return false;
	}

  private:
	vangers::network::NetworkObjectStore &objects_;
};

LiveNetworkBridge live_network_bridge(
	vangers::legacy::runtime().network_session.objects
);

void QueueLiveEntityEvent(
	vangers::script::LiveNetworkEventKind kind,
	const vangers::network::NetworkObjectRecord &record
) {
	vangers::script::LiveScriptSession *session = uvsLiveScriptingSession();
	if (session == nullptr) {
		return;
	}
	const vangers::network::NetworkObjectTypeRegistry registry =
		BuildLocalNetworkObjectTypes();
	vangers::script::LiveNetworkObject entity;
	if (!MakeLiveEntity(record, registry, &entity)) {
		return;
	}
	session->QueueNetworkEvent(kind, std::move(entity));
}

} // namespace

#endif // VANGERS_SCRIPTING

void NetworkAttachLiveSession(vangers::script::LiveScriptSession *session) {
#ifdef VANGERS_SCRIPTING
	if (session != nullptr) {
		session->SetNetworkSink(&live_network_bridge);
		session->SetModeSink(&live_game_mode_bridge);
	}
#else
	(void)session;
#endif
}

void NetworkGameModeSyncLiveSession(
	vangers::script::LiveScriptSession *session,
	std::uint64_t tick
) {
#ifdef VANGERS_SCRIPTING
	if (session == nullptr) {
		return;
	}
	vangers::script::LiveGameModeContext context;
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (mode != nullptr) {
		context.active = true;
		context.name = mode->name;
		context.kind = mode->kind;
		context.host = network_game_is_host;
		context.world = vangers::legacy::current_world();
		context.world_name = uvsLiveCurrentWorldName();
		context.map_size_x = static_cast<int>(map_size_x);
		context.map_size_y = static_cast<int>(map_size_y);
		context.station = vangers::legacy::global_station();
		context.tick = tick;
		context.now_ms = SDL_GetTicks();
		context.slot_field = mode->slot_field;
		for (const vangers::network::NetworkGameSettingValue &field :
			 active_game_settings.settings_values) {
			vangers::script::LiveNetworkProperty value;
			value.name = field.name;
			if (field.type == 2) {
				value.type = vangers::script::LiveNetworkPropertyType::Bool;
				value.int_value = field.int_value != 0 ? 1 : 0;
			} else if (field.type == 3) {
				value.type = vangers::script::LiveNetworkPropertyType::Text;
				value.text_value = field.text_value;
			} else {
				value.type = vangers::script::LiveNetworkPropertyType::Int;
				value.int_value = field.int_value;
			}
			context.settings.push_back(std::move(value));
		}
	}
	session->SetGameModeContext(std::move(context));
#else
	(void)session;
	(void)tick;
#endif
}

void NetworkGameModeQuant() {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
		return;
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	game_mode_runtime.Tick(network_game_mode_backend, context);
}

int NetworkGameModeExpectedCheckpoint() {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
		return -1;
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	return game_mode_runtime.ExpectedCheckpoint(network_game_mode_backend, context);
}

int network_game_mode_base_game_type(const char *mode_name) {
#ifdef VANGERS_SCRIPTING
	if (mode_name == nullptr || *mode_name == '\0') {
		return -1;
	}
	const vangers::script::GameModeDefinition *mode =
		FindNetworkGameMode(mode_name);
	if (mode == nullptr || mode->compatibility.legacy_base.empty()) {
		return -1;
	}
	return GameTypeForModeBase(mode->compatibility.legacy_base);
#else
	(void)mode_name;
	return -1;
#endif
}

const char *network_game_mode_title(const char *mode_name) {
#ifdef VANGERS_SCRIPTING
	if (mode_name == nullptr || *mode_name == '\0') {
		return nullptr;
	}
	auto *session = uvsLiveScriptingSession();
	if (session == nullptr) {
		return nullptr;
	}
	const vangers::script::GameModeDefinition *mode =
		FindNetworkGameMode(mode_name);
	if (mode == nullptr) {
		return nullptr;
	}
	return mode->title.empty() ? mode->name.c_str() : mode->title.c_str();
#else
	(void)mode_name;
	return nullptr;
#endif
}

bool NetworkGameModeSpawnPoint(int *x, int *y) {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
#ifdef VANGERS_SCRIPTING
		if (!live_game_mode_bridge.spawn_valid || x == nullptr || y == nullptr) {
			return false;
		}
		*x = live_game_mode_bridge.spawn_x;
		*y = live_game_mode_bridge.spawn_y;
		if (vangers::legacy::my_player_data() != nullptr) {
			vangers::legacy::my_player_data()->x = *x;
			vangers::legacy::my_player_data()->y = *y;
		}
		return true;
#else
		return false;
#endif
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	if (!game_mode_runtime.SpawnPoint(network_game_mode_backend, context, x, y)) {
		return false;
	}
	if (vangers::legacy::my_player_data() != nullptr) {
		vangers::legacy::my_player_data()->x = *x;
		vangers::legacy::my_player_data()->y = *y;
	}
	return true;
}

bool NetworkGameModePassCheckpoint(int checkpoint_index) {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
		return false;
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	return game_mode_runtime.PassCheckpoint(
		network_game_mode_backend, context, checkpoint_index
	);
}

bool NetworkGameModeCheckPass(int x, int y) {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
#ifdef VANGERS_SCRIPTING
		return CheckLuaModePass(*mode, x, y, network_game_mode_backend.Objects());
#else
		(void)x;
		(void)y;
		return false;
#endif
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	return game_mode_runtime.CheckPass(network_game_mode_backend, context, x, y);
}

bool NetworkGameModeConsumePassPoint(int *x, int *y) {
#ifdef VANGERS_SCRIPTING
	if (!live_game_mode_bridge.pass_effect_valid) {
		return false;
	}
	live_game_mode_bridge.pass_effect_valid = false;
	if (x != nullptr) {
		*x = live_game_mode_bridge.pass_effect_x;
	}
	if (y != nullptr) {
		*y = live_game_mode_bridge.pass_effect_y;
	}
	return true;
#else
	(void)x;
	(void)y;
	return false;
#endif
}

int NetworkGameModePassedCheckpointCount() {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
#ifdef VANGERS_SCRIPTING
		const LuaModeProgressSnapshot snapshot = QueryLuaModeProgress(
			*mode,
			vangers::legacy::global_station(),
			network_game_mode_backend.Objects()
		);
		return snapshot.state.has_progress ? snapshot.state.passed : 0;
#else
		return 0;
#endif
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	return game_mode_runtime.PassedCheckpointCount(network_game_mode_backend, context);
}

int NetworkGameModeCheckpointProgress(int station) {
	const vangers::script::GameModeDefinition *mode = ModeForActiveConfig();
	if (IsLuaMode(mode)) {
#ifdef VANGERS_SCRIPTING
		const LuaModeProgressSnapshot snapshot = QueryLuaModeProgress(
			*mode,
			station,
			network_game_mode_backend.Objects()
		);
		return snapshot.state.has_progress ? snapshot.state.passed : -1;
#else
		return -1;
#endif
	}
	const vangers::network::GameModeRuntimeContext context =
		BuildGameModeRuntimeContext(mode);
	return game_mode_runtime.StationPassedCheckpointCount(
		network_game_mode_backend, context, station
	);
}

int identification(XSocket &socket) {
	server_supports_mods = 0;
	server_supports_game_config = 0;
	server_supports_entities = 0;
	char string[256] = "";
	memset(string, 0, 256);
	unsigned int len, identificated = 0;
	int server_protocol = -1;
	int server_replied = 0;
	int unexpected_response = 0;
	START_TIMER(60 * 1000);
	const char *request_str = "Vivat Sicher, Rock'n'Roll forever!!!";
	const char *response_str = "Enter, my son, please...";
	strcpy(string, request_str);
	string[strlen(string) + 1] = CLIENT_VERSION;
	socket.send(string, strlen(string) + 2);
	while (CHECK_TIMER()) {
		if (XSocketPollCancel()) {
			socket.close();
			return 0;
		}
		memset(string, 0, 256);
		if ((len = socket.receive(string, 255, 1000)) != 0) {
			server_replied = 1;
			if (strcmp(string, response_str)) {
				unexpected_response = 1;
				break;
			}
			if (len > strlen(response_str) + 1)
				server_protocol = (unsigned char)string[strlen(response_str) + 1];
			if (!SERVER_VERSION || server_protocol == SERVER_VERSION)
				identificated = 1;
			break;
		}
		if (!socket.is_open())
			break;
	}
	if (!identificated) {
		char error_message[512];
		if (server_replied && !unexpected_response && server_protocol >= 0) {
			snprintf(
				error_message,
				sizeof(error_message),
				"Multiplayer protocol mismatch. The client expects protocol %d, but the server "
				"replied with protocol %d. Please update both the game client and the server.",
				SERVER_VERSION,
				server_protocol
			);
		} else if (server_replied) {
			snprintf(
				error_message,
				sizeof(error_message),
				"The server rejected the multiplayer handshake. Please make sure both the game "
				"client and the server use protocol %d.",
				SERVER_VERSION
			);
		} else {
			snprintf(
				error_message,
				sizeof(error_message),
				"The server did not answer the multiplayer handshake. Please check the server "
				"address and make sure it uses protocol %d.",
				SERVER_VERSION
			);
		}
		std::cout << "Network:identificated is wrong! SV:" << SERVER_VERSION
				  << " SV2:" << server_protocol << " response:" << string << std::endl;
		network_log_printf(
			"IDENTIFICATION_FAILED",
			"server_protocol=%d server_replied=%d unexpected_response=%d",
			server_protocol,
			server_replied,
			unexpected_response
		);
		socket.close();
		// Do not abort the whole game on a connection-level problem: report it
		// to the player through the interface and return to the connection screen.
		network_last_connect_error = error_message;
		return 0;
	}
	// zMod fixed ---------------------------------------------------------

	XBuffer zbuffer(10000);
	const int capability_length = static_cast<int>(strlen(NETWORK_CAPABILITIES));
	zbuffer < short(1 + capability_length) < char(SERVER_TIME_QUERY) < NETWORK_CAPABILITIES;
	if (!socket.send(zbuffer.GetBuf(), zbuffer.tell()))
		return 0;

	Uint64 z_end_time_ = SDL_GetTicks() + 2 * 60 * 1000;
	while (SDL_GetTicks() < z_end_time_) {
		if (XSocketPollCancel()) {
			socket.close();
			return 0;
		}
		if (socket.receive(zbuffer.GetBuf(), zbuffer.length(), 1000))
			break;
		if (!socket.is_open())
			return 0;
	}

	unsigned char zevent_ID;
	short zevent_size;
	int zresponse;

	zbuffer.set(0);
	zbuffer > zevent_size > zevent_ID > zresponse;

	if (zevent_ID == SERVER_TIME) {
		zserver_version = 1;
		const int extra = static_cast<int>(zevent_size) - 5;
		if (extra > 0 && zbuffer.tell() + extra <= zbuffer.length()) {
			const std::string capabilities(
				reinterpret_cast<const char *>(zbuffer.GetBuf() + zbuffer.tell()),
				static_cast<std::size_t>(extra)
			);
			server_supports_mods =
				capabilities.find(MOD_MANIFEST_CAPABILITY) != std::string::npos;
			server_supports_game_config =
				capabilities.find(GAME_SETTINGS_CAPABILITY) != std::string::npos;
			server_supports_entities =
				capabilities.find(OBJECT_CAPABILITY) != std::string::npos;
		}
	}

	// std::cout<<"Client auth: "<<(int)zevent_ID<<" "<<zSERVER_VERSION_RESPONSE<<"
	// "<<(int)zresponse<<" "<<zCLIENT_VERSION<<std::endl;
	if (zevent_ID == zSERVER_VERSION_RESPONSE) {
		if (zCLIENT_VERSION == zresponse) {
			zserver_version = zresponse;
		} else {
			// NEED SEE!
			//     ErrH.Abort(zSTR_WRONG_VERSION);
			//    return 0;
		}
	}
	// /zMod ---------------------------------------------------------

	return 1;
}
void ServersList::clear_states() {
	ServerFindChain *p;
	while ((p = first()) != 0) {
		remove(p);
		delete p;
	}
}
int ServersList::talk_to_server(int IP, int port, char *domain_name, int only_new_game) {
	network_last_connect_error.clear();
	XSocket sock;
	if (IP) {
		sock.open(IP, port);
	} else {
		if (!domain_name)
			return 0;
		// 		if(!iProxyUsage || !iProxyServer)
		sock.open(domain_name, port);
		// 		else
		// 			sock.open_by_socks5(domain_name,port,iProxyServer,iProxyPort);
	}
	if (!sock || !identification(sock))
		return 0;
	if (XSocketWasCancelled())
		return 0;

	XBuffer servers_buffer(10000);
	servers_buffer < short(1) < char(GAMES_LIST_QUERY);
	if (!sock.send(servers_buffer.GetBuf(), servers_buffer.tell()))
		return 0;

	START_TIMER(60 * 1000);
	while (CHECK_TIMER()) {
		if (XSocketPollCancel())
			return 0;
		if (sock.receive(servers_buffer.GetBuf(), servers_buffer.length(), 1000))
			break;
		if (!sock.is_open())
			return 0;
	}

	ServerFindChain *p;
	unsigned char n_games, event_ID;
	int game_ID;
	char game_name[257];
	short event_size;
	servers_buffer.set(0);
	servers_buffer > event_size > event_ID > n_games;
	if (event_ID != GAMES_LIST_RESPONSE)
		return 0;
	if (only_new_game)
		n_games = 0;
	for (int i = 0; i < n_games; i++) {
		servers_buffer > game_ID > game_name;
		std::cout << "game_ID:" << game_ID << " game_name:" << game_name << std::endl;
		p = new ServerFindChain(IP, port, domain_name, game_ID, game_name);
		append(p);
	}
	p = new ServerFindChain(IP, port, domain_name, 0, 0);
	append(p);
	return n_games + 1;
}

int ServersList::find_servers_in_the_internet(char *host_name, int host_port) {
	clear_states();
	strcpy(domain_name, host_name);
	return talk_to_server(0, host_port, domain_name);
}

/***********************************************************************
				Output Event Buffer
***********************************************************************/
int OutputEventBuffer::full_event_size(int index) {
	return *((short *)(address() + index)) + 2;
}
void OutputEventBuffer::create_permanent_object(int ID, int x, int y, int radius, int flags) {
	n_event++;
	pointer_to_size_of_event = tell();
	*this < short(0) < (unsigned char)(CREATE_PERMANENT_OBJECT | flags);
	*this < ID < (unsigned int)GLOBAL_CLOCK() < (unsigned short)x < (unsigned short)y <
		(unsigned short)radius;
	OUT_EVENTS_LOG1(CREATE_PERMANENT_OBJECT, ID);
}
void OutputEventBuffer::update_object(int ID, int x, int y, int flags) {
	n_event++;
	pointer_to_size_of_event = tell();
	*this < short(0) < (unsigned char)(UPDATE_OBJECT | flags);
	*this < ID < (unsigned int)GLOBAL_CLOCK() < (unsigned short)x < (unsigned short)y;
	OUT_EVENTS_LOG1(UPDATE_OBJECT, ID);
}
void OutputEventBuffer::delete_object(int ID) {
	n_event++;
	pointer_to_size_of_event = tell();
	*this < short(0) < (unsigned char)DELETE_OBJECT < ID < (unsigned int)GLOBAL_CLOCK();
	OUT_EVENTS_LOG1(DELETE_OBJECT, ID);
}
void OutputEventBuffer::begin_item_transfer(
	int transfer_type,
	int oldID,
	int newID,
	int x,
	int y,
	int radius,
	int
) {
	n_event++;
	pointer_to_size_of_event = tell();
	unsigned int time = GLOBAL_CLOCK();
	*this < short(0) < (unsigned char)ITEM_TRANSFER < (unsigned char)transfer_type;
	*this < oldID < time < (unsigned char)1;
	*this < newID < time < (unsigned short)x < (unsigned short)y < (unsigned short)radius;
	OUT_EVENTS_LOG1(ITEM_TRANSFER, newID);
	network_log_printf(
		"OUT",
		"ITEM_TRANSFER transfer_type=%d old_id=0x%08X new_id=0x%08X x=%d y=%d radius=%d",
		transfer_type,
		(unsigned int)oldID,
		(unsigned int)newID,
		x,
		y,
		radius
	);
}
void OutputEventBuffer::begin_create_z_object(int Type, int ID) {
	n_event++;
	pointer_to_size_of_event = tell();
	*this < short(0) < (unsigned char)zCREATE_OBJECT_BY_CLIENT < (unsigned int)GLOBAL_CLOCK() <
		(unsigned char)Type < (unsigned char)ID;
	OUT_EVENTS_LOG(zCREATE_OBJECT_BY_CLIENT);
}
void OutputEventBuffer::begin_server_data() {
	n_event++;
	pointer_to_size_of_event = tell();
	*this < short(0) < (unsigned char)SET_GAME_DATA;
	OUT_EVENTS_LOG(SET_GAME_DATA);
}
void OutputEventBuffer::begin_direct_send(unsigned int mask) {
	n_event++;
	pointer_to_size_of_event = tell();
	*this < short(0) < (unsigned char)DIRECT_SENDING < mask;
	OUT_EVENTS_LOG(DIRECT_SENDING);
}
void OutputEventBuffer::set_world(int world, int y_size_of_world) {
	n_event++;
	*this < short(4) < (unsigned char)SET_WORLD < (unsigned char)world <
		(unsigned short)y_size_of_world;
	OUT_EVENTS_LOG1(SET_WORLD, world);
	network_log_printf(
		"OUT", "SET_WORLD requested_world=%d world_y_size=%d", world, y_size_of_world
	);
}
void OutputEventBuffer::set_position(int x, int y, int y_half_size_of_screen) {
	n_event++;
	*this < short(7) < (unsigned char)SET_POSITION < (unsigned short)x < (unsigned short)y <
		(unsigned short)y_half_size_of_screen;
	OUT_EVENTS_LOG1(SET_POSITION, y);
	network_log_printf(
		"OUT", "SET_POSITION x=%d y=%d y_half_size_of_screen=%d", x, y, y_half_size_of_screen
	);
	for (int i = pointer_to_the_first_event; i < pointer_to_the_last_event;
		i += full_event_size(i)) {
		if (*((unsigned char *)(address() + i + 2)) == SET_POSITION) {
			int event_size = full_event_size(i);
			memmove(address() + i, address() + i + event_size, tell() - (i + event_size));
			offset -= event_size;
			pointer_to_the_last_event -= event_size;
			n_event--;
			OUT_EVENTS_LOG(Pack_SetPosition);
			break;
		}
	}
}

void OutputEventBuffer::register_name(char *name, char *password) {
	n_event++;
	*this < short(1 + strlen(name) + 1 + strlen(password) + 1) < (unsigned char)(REGISTER_NAME) <
		name < char(0) < password < char(0);
	OUT_EVENTS_LOG(REGISTER_NAME);
	network_log_printf("OUT", "REGISTER_NAME player_name=\"%s\"", name ? name : "");
}
void OutputEventBuffer::begin_event(int event_ID) {
	if (pointer_to_size_of_event != -1)
		ErrH.Abort("There wasn't an end of event");
	pointer_to_size_of_event = offset;
	*this < short(0) < (unsigned char)event_ID;
}

static void network_log_out_event_from_buffer(char *event_ptr) {
	short event_size = *((short *)event_ptr);
	unsigned char event_ID = *((unsigned char *)(event_ptr + 2));
	int event = event_ID & (~ECHO_EVENT);

	switch (event) {
	case CREATE_OBJECT: {
		int object_ID = *((int *)(event_ptr + 3));
		unsigned int time = *((unsigned int *)(event_ptr + 7));
		unsigned short x = *((unsigned short *)(event_ptr + 11));
		unsigned short y = *((unsigned short *)(event_ptr + 13));
		unsigned short radius = *((unsigned short *)(event_ptr + 15));
		network_log_object_event(
			"OUT",
			event,
			object_ID,
			vangers::legacy::global_station(),
			(int)time,
			(int)x,
			(int)y,
			(int)radius,
			event_size - 15,
			"queued"
		);
		break;
	}
	case UPDATE_OBJECT: {
		int object_ID = *((int *)(event_ptr + 3));
		unsigned int time = *((unsigned int *)(event_ptr + 7));
		unsigned short x = *((unsigned short *)(event_ptr + 11));
		unsigned short y = *((unsigned short *)(event_ptr + 13));
		network_log_object_event(
			"OUT",
			event,
			object_ID,
			vangers::legacy::global_station(),
			(int)time,
			(int)x,
			(int)y,
			-1,
			event_size - 13,
			"queued"
		);
		break;
	}
	case DELETE_OBJECT: {
		int object_ID = *((int *)(event_ptr + 3));
		unsigned int time = *((unsigned int *)(event_ptr + 7));
		network_log_object_event(
			"OUT",
			event,
			object_ID,
			vangers::legacy::global_station(),
			(int)time,
			-1,
			-1,
			-1,
			event_size - 9,
			"queued"
		);
		break;
	}
	case ITEM_TRANSFER: {
		unsigned char transfer_type = *((unsigned char *)(event_ptr + 3));
		int old_ID = *((int *)(event_ptr + 4));
		unsigned int old_time = *((unsigned int *)(event_ptr + 8));
		int new_ID = *((int *)(event_ptr + 13));
		unsigned int new_time = *((unsigned int *)(event_ptr + 17));
		unsigned short x = *((unsigned short *)(event_ptr + 21));
		unsigned short y = *((unsigned short *)(event_ptr + 23));
		unsigned short radius = *((unsigned short *)(event_ptr + 25));
		network_log_printf(
			"OUT",
			"ITEM_TRANSFER transfer_type=%d old_id=0x%08X new_id=0x%08X old_time=%u new_time=%u "
			"x=%d y=%d radius=%d body_size=%d decision=queued",
			(int)transfer_type,
			(unsigned int)old_ID,
			(unsigned int)new_ID,
			old_time,
			new_time,
			(int)x,
			(int)y,
			(int)radius,
			event_size - 25
		);
		break;
	}
	default:
		network_log_printf(
			"OUT",
			"%s body_size=%d raw_event=0x%02X",
			network_event_name(event),
			event_size - 1,
			event_ID
		);
		break;
	}
}

void OutputEventBuffer::end_body() {
	int i;
	if (pointer_to_size_of_event < 0)
		ErrH.Abort("There wasn't a beginning of event");

	// std::cout<<"OutputEventBuffer::end_body size:"<<tell() - pointer_to_size_of_event -
	// sizeof(short int)<<std::endl;
	*(short *)(address() + pointer_to_size_of_event) =
		tell() - pointer_to_size_of_event - sizeof(short int);
	network_log_out_event_from_buffer(address() + pointer_to_size_of_event);

	int ev_ID, event_ID = *(unsigned char *)(address() + pointer_to_size_of_event + 2);
	if ((event_ID & (~ECHO_EVENT)) == UPDATE_OBJECT) {
		int object_ID = *(int *)(address() + pointer_to_size_of_event + 3);
		for (i = pointer_to_the_first_event; i < pointer_to_the_last_event;
			i += full_event_size(i)) {
			ev_ID = *((unsigned char *)(address() + i + 2));
			if ((ev_ID & (~ECHO_EVENT)) == UPDATE_OBJECT) {
				if (*((int *)(address() + i + 3)) == object_ID) {
					int event_size = full_event_size(i);
					memmove(address() + i, address() + i + event_size, tell() - (i + event_size));
					*(unsigned char *)(address() + pointer_to_size_of_event + 2) |=
						ev_ID & ECHO_EVENT;
					offset -= event_size;
					pointer_to_the_last_event -= event_size;
					n_event--;
					OUT_EVENTS_LOG1(Pack_update, object_ID);
					break;
				}
			}
		}
	}
	pointer_to_size_of_event = -1;
}
int OutputEventBuffer::send(int system_send, XSocket &sock) {
	if (pointer_to_size_of_event > 0)
		ErrH.Abort("There wasn't an end of event");
	int sent_size = 0;
	// if(sock() && (system_send | enable_send))
	if (sock.is_open()) {
		// Synchronous protocol requests are followed immediately by a response wait, so they must
		// enter SDL3_net's ordered queue even while an earlier realtime batch is still pending.
		sent_size =
			system_send ? sock.send(address(), tell()) : sock.send_if_ready(address(), tell());
		// if(!system_send)
		//	enable_send = 0;
	}
	int unsent_size = tell() - sent_size;
	n_sended_bytes += sent_size;
	if (sent_size == 0 && tell() > 0 && !sock.is_open())
		network_log_printf(
			"SOCKET_ERROR",
			"send_failed requested_size=%d sent_size=%d socket_alive=%d",
			tell(),
			sent_size,
			sock.is_open()
		);
#ifdef _FOUT_
	if (sent_size)
		fout < "Send: " <= SDL_GetTicks() < "\t" <= sent_size < "\t" <= unsent_size < "\t" <=
			n_event < "\n";
#endif
	if (!unsent_size) {
		n_sended_events += n_event;
		pointer_to_the_first_event = 0;
		pointer_to_the_last_event = 0;
		n_event = 0;
		offset = 0;
	} else {
		OUT_EVENTS_LOG1(Send_would_block, unsent_size);
		network_log_printf(
			"SOCKET_ERROR",
			"send_would_block sent_size=%d unsent_size=%d n_event=%d",
			sent_size,
			unsent_size,
			n_event
		);
		now_unsent_size = unsent_size;

		while (pointer_to_the_first_event < sent_size) {
			pointer_to_the_first_event += full_event_size(pointer_to_the_first_event);
			n_sended_events++;
			n_event--;
		}

		if (sent_size) {
			memmove(buf, buf + sent_size, unsent_size);
			offset -= sent_size;
			pointer_to_the_first_event -= sent_size;
		}
		pointer_to_the_last_event = offset;
	}
	return sent_size;
}
int OutputEventBuffer::send_simple_query(int event, XSocket &sock) {
	if (pointer_to_size_of_event > 0)
		ErrH.Abort("There wasn't an end of event");
	n_event++;
	*this < short(1) < (unsigned char)event;
	OUT_EVENTS_LOG1(send_simple_query, event);
	network_log_printf("OUT", "%s body_size=0", network_event_name(event));
	return send(1, sock);
}
int OutputEventBuffer::send_simple_query(int event, unsigned char data, XSocket &sock) {
	n_event++;
	*this < short(2) < (unsigned char)event < data;
	OUT_EVENTS_LOG1(send_simple_query, event);
	network_log_printf("OUT", "%s data0=%d body_size=1", network_event_name(event), (int)data);
	return send(1, sock);
}
int OutputEventBuffer::send_simple_query(
	int event,
	unsigned char data1,
	unsigned char data2,
	XSocket &sock
) {
	n_event++;
	*this < short(3) < (unsigned char)event < data1 < data2;
	OUT_EVENTS_LOG1(send_simple_query, event);
	network_log_printf(
		"OUT", "%s data0=%d data1=%d body_size=2", network_event_name(event), (int)data1, (int)data2
	);
	return send(1, sock);
}
void OutputEventBuffer::set_player_body(PlayerBody &body) {
	n_event++;
	*this < short(1 + sizeof(PlayerBody)) < (unsigned char)SET_PLAYER_DATA;
	write(&body, sizeof(PlayerBody));
	OUT_EVENTS_LOG(SET_PLAYER_DATA);
	network_log_printf(
		"OUT",
		"SET_PLAYER_DATA body_size=%d NetID=0x%08X world=%d color=%d",
		(int)sizeof(PlayerBody),
		(unsigned int)body.NetID,
		body.world,
		body.color
	);
}

/***********************************************************************
				Input Event Buffer
***********************************************************************/
int InputEventBuffer::receive(XSocket &sock, int dont_free) {
	restore_connection();

	if (next_event_pointer != tell()) {
		XBuffer str;
		str < "Connection's problems: " <= event_ID < "  " <= object_ID < "  " <=
			next_event_pointer - tell();
		ErrH.Abort(str.GetBuf(), XERR_USER);
	}

	if (next_event_pointer && !dont_free) {
		if (filled_size != next_event_pointer) {
			memmove(address(), address() + next_event_pointer, filled_size - next_event_pointer);
		}
		filled_size -= next_event_pointer;
		offset = next_event_pointer = 0;
	}

	int add_size = sock.receive(address() + filled_size, length() - filled_size);
	filled_size += add_size;
	n_received_bytes += add_size;
	if (add_size)
		enable_send = 1;
	if (!add_size && !sock) {
		network_log_printf(
			"SOCKET_ERROR",
			"receive_failed filled_size=%u next_event_pointer=%u",
			filled_size,
			next_event_pointer
		);
		network_log_printf(
			"SOCKET_CLOSED",
			"reason=receive_failed filled_size=%u next_event_pointer=%u",
			filled_size,
			next_event_pointer
		);
	}
#ifdef _FOUT_
	if (add_size)
		fout < "Receive: " <= SDL_GetTicks() < "\t" <= add_size < "\n";
#endif
	// std::cout<<"InputEventBuffer::receive "<<add_size<<" "<<std::endl;
	return next_event();
}

int InputEventBuffer::receive_waiting_for_event(int event, XSocket &sock, int skip_if_aint) {
	// std::cout<<"InputEventBuffer::receive_waiting_for_event "<<event<<std::endl;
	if (XSocketPollCancel()) {
		event_ID = 0;
		offset = next_event_pointer = 0;
		return 0;
	}
	receive(sock);
	if (!sock) {
		network_log_printf(
			"WAIT",
			"receive_waiting_for_event event=%s result=socket_closed",
			network_event_name(event)
		);
		if (!skip_if_aint && !XSocketWasCancelled()) {
			if (lang() == RUSSIAN) {
				ErrH.Abort("Сервер не отвечает", XERR_USER, event);
			} else {
				ErrH.Abort("Time out of Server's response receiving", XERR_USER, event);
			}
		}
		event_ID = 0;
		offset = next_event_pointer = 0;
		return 0;
	}
	START_TIMER(120 * 1000);
	for (;;) {
		while (current_event()) {
			// std::cout<<"current_event:"<<(int)current_event()<<" clock:"<<SDL_GetTicks()<<"
			// _end_time_:"<<_end_time_<<std::endl;
			if (current_event() == event) {
				// std::cout<<"ok"<<std::endl;
				unsigned int size = (unsigned int)event_size + 2;
				if (next_event_pointer < size || next_event_pointer > filled_size) {
					ErrH.Abort("Bad network event buffer", XERR_USER, event);
					event_ID = 0;
					offset = next_event_pointer = 0;
					return 0;
				}
				unsigned int prefix = next_event_pointer - size;
				if (prefix > 0) {
					std::vector<char> event_copy(size);
					memcpy(event_copy.data(), buf + prefix, size);
					memmove(buf + size, buf, prefix);
					memcpy(buf, event_copy.data(), size);
					// offset = next_event_pointer = size - body_size;
					offset = next_event_pointer = 0;
					return next_event();
				}
				return event;
			}
			ignore_event();
			next_event();
		}

		if (!CHECK_TIMER())
			break;

		if (XSocketPollCancel()) {
			event_ID = 0;
			offset = next_event_pointer = 0;
			return 0;
		}

		receive(sock, 1);
		if (!sock)
			break;
	}
	if (!skip_if_aint && !XSocketWasCancelled()) {
		network_log_printf(
			"WAIT", "receive_waiting_for_event event=%s result=timeout", network_event_name(event)
		);
		if (lang() == RUSSIAN) {
			ErrH.Abort("Сервер не отвечает", XERR_USER, event);
		} else {
			ErrH.Abort("Time out of Server's response receiving", XERR_USER, event);
		}
	}
	event_ID = 0;
	offset = next_event_pointer = 0;
	return 0;
}

int InputEventBuffer::next_event() {
	vangers::network::NetworkObjectStore *objects = object_store_;
	if (objects == nullptr) {
		objects = &vangers::legacy::runtime().network_session.objects;
		object_store_ = objects;
	}
	int prev_event_ID = event_ID;
	event_ID = 0;

	// std::cout<<"InputEventBuffer::next_event event_ID:"<<(int)event_ID<<"
	// client_ID:"<<(int)client_ID<<" next_event_pointer:"<<next_event_pointer
	//		 <<" filled_size:"<<filled_size<<std::endl;
	if (next_event_pointer + 2 > filled_size) {
		return 0;
	}
	if (next_event_pointer != tell()) {
		XBuffer str;
		str < "Connection's problems: " <= prev_event_ID < "  " <= object_ID < "  " <=
			next_event_pointer - tell();
		ErrH.Abort(str.GetBuf(), XERR_USER);
	}

	*this > event_size;
	// std::cout<<"event_size:"<<(int)event_size<<std::endl;
	unsigned int new_pointer = next_event_pointer + event_size + 2;
	if (new_pointer > filled_size) {
		set(next_event_pointer);
		return 0;
	}
	next_event_pointer = new_pointer;
	if (!event_size)
		return next_event();

	n_received_events++;

	*this > event_ID;

	// std::cout<<"event_ID:"<<(int)event_ID<<std::endl;
	unsigned char factory_number, ammo_count;
	zCreateObjectQueue *temp;
	if (event_ID == zCREATE_OBJECT_BY_SERVER) {
		std::cout << "zCREATE_OBJECT_BY_SERVER" << std::endl;
		// zmod - пакет "создай предмед"
		*this > factory_number > ammo_count;
		body_size = 0;
		if (vangers::legacy::my_player_body().BirthTime) {
			temp = new zCreateObjectQueue(factory_number, vangers::legacy::my_player_body().world);
			if (z_create_object_queue) {
				temp->next = z_create_object_queue;
				z_create_object_queue->prev = temp;
			}
			z_create_object_queue = temp;
		}
	} else if (!(event_ID & AUXILIARY_EVENT)) {
		*this > object_ID;
		switch (event_ID) {
		case UPDATE_OBJECT:
			*this > client_ID > time > x > y;
			body_size = event_size - 14;
			break;
		case HIDE_OBJECT:
			body_size = 0;
			client_ID = 0;
			time = 0;
			x = y = 0;
			break;
		case DELETE_OBJECT:
			*this > client_ID > time;
			body_size = event_size - 10;
			break;
		default:
			ErrH.Abort("Received unknown event", XERR_USER, event_ID);
		}

		if (network_snapshot_should_ignore_before_begin()) {
			network_log_object_event(
				"IN",
				event_ID,
				object_ID,
				client_ID,
				time,
				event_ID == UPDATE_OBJECT ? x : -1,
				event_ID == UPDATE_OBJECT ? y : -1,
				-1,
				body_size,
				"ignored_before_snapshot_begin"
			);
			ignore_event();
		}
		if (event_ID && NON_GLOBAL_OBJECT(object_ID)) {
			if (!enable_transferring) {
				IN_EVENTS_LOG1(Disable_query, object_ID);
				network_log_object_event(
					"IN",
					event_ID,
					object_ID,
					client_ID,
					time,
					event_ID == UPDATE_OBJECT ? x : -1,
					event_ID == UPDATE_OBJECT ? y : -1,
					-1,
					body_size,
					"ignored_disable_transferring"
				);
				ignore_event();
			}
			if (event_ID && GET_WORLD(object_ID) != vangers::legacy::current_world()) {
				IN_EVENTS_LOG1(Receive_from_another_world, object_ID);
				network_log_object_event(
					"IN",
					event_ID,
					object_ID,
					client_ID,
					time,
					event_ID == UPDATE_OBJECT ? x : -1,
					event_ID == UPDATE_OBJECT ? y : -1,
					-1,
					body_size,
					"ignored_wrong_world"
				);
				ignore_event();
			}
		}
		if (event_ID) {
			if (event_ID == UPDATE_OBJECT) {
				if (GET_OBJECT_TYPE(object_ID) == NID_VANGER) {
					PlayerData *p = vangers::legacy::players_list().find(client_ID);
					if (p) {
						p->x = x;
						p->y = y;
					}
				}
				delay_time += GLOBAL_CLOCK() - time;
				delay_time_counter++;
				IN_EVENTS_LOG1(UPDATE_OBJECT, object_ID);
			} else if (event_ID == DELETE_OBJECT) {
				delay_time += GLOBAL_CLOCK() - time;
				delay_time_counter++;
				IN_EVENTS_LOG1(DELETE_OBJECT, object_ID);
			} else if (event_ID == HIDE_OBJECT) {
				IN_EVENTS_LOG1(HIDE_OBJECT, object_ID);
			}
			network_log_object_event(
				"IN",
				event_ID,
				object_ID,
				client_ID,
				time,
				event_ID == UPDATE_OBJECT ? x : -1,
				event_ID == UPDATE_OBJECT ? y : -1,
				-1,
				body_size,
				network_snapshot_loading() ? "snapshot_entry" : "parsed"
			);
		}
	} else {
		IN_EVENTS_LOG1(AXILIARY_EVENT, event_ID);
		switch (event_ID) {
		case SERVER_TIME:
			// zmod
			z_time_collect();
			*this > time;
			if (enable_transferring) {
				ignore_event();
				if (!lag_averaging_t0.empty()) {
					int dt = static_cast<int>(SDL_GetTicks() - lag_averaging_t0.get());
					// if(dt > 100 && dt < 20000) {
					average_lag = dt;
					// }
				}
			}
			body_size = 0;
			network_log_printf(
				"IN", "SERVER_TIME server_time=%d average_lag=%d", time, average_lag
			);
			break;
		case ATTACH_TO_GAME_RESPONSE:
		case GAME_DATA_RESPONSE:
		case SET_WORLD_RESPONSE:
		case RESTORE_CONNECTION_RESPONSE:
		case TOP_LIST_RESPONSE:
		case zGAME_DATA_RESPONSE: // zmod
		case zTIME_RESPONSE:	  // zmod
			body_size = event_size - 1;
			network_log_printf("IN", "%s body_size=%d", network_event_name(event_ID), body_size);
			break;
		case TOTAL_LIST_OF_PLAYERS_DATA:
			body_size = event_size - 1;
			network_log_printf("IN", "%s body_size=%d", network_event_name(event_ID), body_size);
			if (network_snapshot_waiting_for_begin()) {
				network_log_printf(
					"SNAPSHOT",
					"event=%s body_size=%d state=%s snapshot_world=%d "
					"decision=ignored_before_snapshot_begin",
					network_event_name(event_ID),
					body_size,
					network_snapshot_state_name(network_snapshot_state),
					network_snapshot_world
				);
				ignore_event();
			}
			break;
		case WORLD_SNAPSHOT_BEGIN:
		case WORLD_SNAPSHOT_END: {
			body_size = event_size - 1;
			int marker_world = -1;
			if (body_size >= 1)
				marker_world = get_byte();
			network_snapshot_log_marker(event_ID, body_size, marker_world);
			if (marker_world < 0) {
				network_log_printf(
					"SNAPSHOT",
					"state=%s expected_world=%d marker=%s decision=malformed_missing_world",
					network_snapshot_state_name(network_snapshot_state),
					network_snapshot_world,
					network_event_name(event_ID)
				);
			} else if (event_ID == WORLD_SNAPSHOT_BEGIN) {
				network_snapshot_begin(marker_world);
			} else {
				network_snapshot_end(marker_world);
			}
			body_size = 0;
			break;
		}
		case ITEM_STATE:
			if (event_size < 19)
				ErrH.Abort("Bad ITEM_STATE", XERR_USER, event_size);
			*this > item_state;
			*this > item_previous_ID;
			*this > object_ID;
			*this > client_ID;
			*this > time;
			*this > x;
			*this > y;
			body_size = event_size - 19;
			if (network_snapshot_should_ignore_before_begin()) {
				network_log_object_event(
					"IN",
					event_ID,
					object_ID,
					client_ID,
					time,
					x,
					y,
					-1,
					body_size,
					"ignored_before_snapshot_begin"
				);
				ignore_event();
			}
			if (NON_GLOBAL_OBJECT(object_ID)) {
				if (event_ID && !enable_transferring) {
					network_log_object_event(
						"IN",
						event_ID,
						object_ID,
						client_ID,
						time,
						x,
						y,
						-1,
						body_size,
						"ignored_disable_transferring"
					);
					ignore_event();
				} else if (event_ID && GET_WORLD(object_ID) != vangers::legacy::current_world()) {
					network_log_object_event(
						"IN",
						event_ID,
						object_ID,
						client_ID,
						time,
						x,
						y,
						-1,
						body_size,
						"ignored_wrong_world"
					);
					ignore_event();
				}
			}
			if (event_ID) {
				delay_time += GLOBAL_CLOCK() - time;
				delay_time_counter++;
				network_log_printf(
					"IN",
					"ITEM_STATE state=%d previous_id=0x%08X item_id=0x%08X creator=%d time=%d x=%d "
					"y=%d body_size=%d decision=%s",
					(int)item_state,
					(unsigned int)item_previous_ID,
					(unsigned int)object_ID,
					(int)client_ID,
					time,
					(int)x,
					(int)y,
					(int)body_size,
					network_snapshot_loading() ? "snapshot_entry" : "parsed"
				);
			}
			break;
		case ITEM_REMOVED:
			if (event_size < 10)
				ErrH.Abort("Bad ITEM_REMOVED", XERR_USER, event_size);
			*this > object_ID;
			*this > item_removed_paired_ID;
			*this > item_removed_reason;
			client_ID = 0;
			time = 0;
			x = y = 0;
			body_size = 0;
			if (network_snapshot_should_ignore_before_begin()) {
				network_log_object_event(
					"IN",
					event_ID,
					object_ID,
					client_ID,
					time,
					-1,
					-1,
					-1,
					body_size,
					"ignored_before_snapshot_begin"
				);
				ignore_event();
			}
			if (event_ID && NON_GLOBAL_OBJECT(object_ID) && GET_WORLD(object_ID) != vangers::legacy::current_world()) {
				network_log_object_event(
					"IN",
					event_ID,
					object_ID,
					client_ID,
					time,
					-1,
					-1,
					-1,
					body_size,
					"ignored_wrong_world"
				);
				ignore_event();
			}
			if (event_ID) {
				network_log_printf(
					"IN",
					"ITEM_REMOVED item_id=0x%08X paired_id=0x%08X reason=%d decision=%s",
					(unsigned int)object_ID,
					(unsigned int)item_removed_paired_ID,
					(int)item_removed_reason,
					network_snapshot_loading() ? "snapshot_entry" : "parsed"
				);
			}
			break;

		case PLAYERS_NAME:
		case PLAYERS_POSITION:
		case PLAYERS_WORLD:
		case PLAYERS_STATUS:
		case PLAYERS_DATA:
		case PLAYERS_RATING:
			network_log_printf(
				"IN", "%s body_size=%d", network_event_name(event_ID), event_size - 1
			);
			if (network_snapshot_waiting_for_begin()) {
				body_size = event_size - 1;
				network_log_printf(
					"SNAPSHOT",
					"event=%s body_size=%d state=%s snapshot_world=%d "
					"decision=ignored_before_snapshot_begin",
					network_event_name(event_ID),
					body_size,
					network_snapshot_state_name(network_snapshot_state),
					network_snapshot_world
				);
				ignore_event();
			} else {
				vangers::legacy::players_list().single_parsing(event_ID);
				body_size = 0;
				next_event();
			}
			// ignore_event();
			break;

		case MOD_MANIFEST_ACK:
			body_size = event_size - 1;
			network_log_printf(
				"IN", "MOD_MANIFEST_ACK body_size=%d", static_cast<int>(body_size)
			);
			break;

		case GAME_SETTINGS_RESPONSE:
			body_size = event_size - 1;
			network_log_printf(
				"IN", "GAME_SETTINGS_RESPONSE body_size=%d", static_cast<int>(body_size)
			);
			break;

		case OBJECT_TYPES_ACK:
			body_size = event_size - 1;
			network_log_printf(
				"IN", "OBJECT_TYPES_ACK body_size=%d", static_cast<int>(body_size)
			);
			break;

		case OBJECT_CREATED:
		case OBJECT_UPDATED:
		case OBJECT_SNAPSHOT: {
			const unsigned int body = event_size - 1;
			std::vector<std::uint8_t> payload(body);
			if (body != 0) {
				read(payload.data(), body);
			}
			std::string error;
			vangers::network::NetworkObjectRecord record;
			bool parsed = false;
			if (event_ID == OBJECT_CREATED) {
				std::uint32_t client_seq = 0;
				parsed = vangers::network::ParseNetworkObjectCreated(
					payload.data(),
					payload.size(),
					&client_seq,
					&record,
					&error
				);
				if (parsed) {
					record.client_seq = client_seq;
				}
			} else {
				parsed = vangers::network::ParseNetworkObjectRecord(
					payload.data(),
					payload.size(),
					&record,
					&error
				);
			}
			const bool existed =
				parsed && objects->Find(record.id.ToU64()) != nullptr;
			if (!parsed) {
				network_log_printf(
					"IN",
					"ENTITY event=%s result=invalid error=%s",
					network_event_name(event_ID),
					error.c_str()
				);
			} else {
				objects->ApplyParsedRecord(record);
				if (event_ID == OBJECT_SNAPSHOT) {
					objects->SetSnapshotReceived(true);
				}
#ifdef VANGERS_SCRIPTING
				game_mode_runtime.OnObjectChanged(
					BuildGameModeRuntimeContext(ModeForActiveConfig()), record
				);
				vangers::script::LiveNetworkEventKind kind =
					vangers::script::LiveNetworkEventKind::Updated;
				if (event_ID == OBJECT_SNAPSHOT ||
					(event_ID == OBJECT_CREATED && !existed)) {
					kind = vangers::script::LiveNetworkEventKind::Created;
				}
				QueueLiveEntityEvent(kind, record);
#else
				(void)existed;
#endif
			}
			body_size = 0;
			break;
		}

		case OBJECT_REMOVED: {
			const unsigned int body = event_size - 1;
			std::vector<std::uint8_t> payload(body);
			if (body != 0) {
				read(payload.data(), body);
			}
			std::string error;
#ifdef VANGERS_SCRIPTING
			vangers::network::NetworkObjectDeleteRequest live_request;
			const bool live_parsed = vangers::network::ParseNetworkObjectDelete(
				payload.data(),
				payload.size(),
				&live_request,
				&error
			);
			const vangers::network::NetworkObjectRecord *live_stored =
				live_parsed ? objects->Find(live_request.id.ToU64()) : nullptr;
			vangers::script::LiveNetworkObject live_removed;
			const bool live_have_removed =
				live_stored != nullptr &&
				MakeLiveEntity(
					*live_stored, BuildLocalNetworkObjectTypes(), &live_removed
				);
#endif
			if (!objects->ApplyRemoved(payload.data(), payload.size(), &error)) {
				network_log_printf(
					"IN", "OBJECT_REMOVED result=invalid error=%s", error.c_str()
				);
			}
#ifdef VANGERS_SCRIPTING
			else if (live_have_removed) {
				vangers::script::LiveScriptSession *session = uvsLiveScriptingSession();
				if (session != nullptr) {
					session->QueueNetworkEvent(
						vangers::script::LiveNetworkEventKind::Removed,
						std::move(live_removed)
					);
				}
			}
#endif
			body_size = 0;
			break;
		}

		case OBJECT_REJECTED: {
			const unsigned int body = event_size - 1;
			std::vector<std::uint8_t> payload(body);
			if (body != 0) {
				read(payload.data(), body);
			}
			vangers::network::NetworkObjectRejected rejection;
			std::string error;
			if (!vangers::network::ParseNetworkObjectRejected(
					payload.data(),
					payload.size(),
					&rejection,
					&error
				)) {
				network_log_printf(
					"IN", "OBJECT_REJECTED result=invalid error=%s", error.c_str()
				);
			} else {
				network_log_printf(
					"OBJECT_REJECTED",
					"result=rejected op=%d client_seq=%u object_id=%llu code=%s message=%s",
					static_cast<int>(rejection.operation),
					static_cast<unsigned int>(rejection.client_seq),
					static_cast<unsigned long long>(rejection.object_id),
					rejection.code.c_str(),
					rejection.message.c_str()
				);
#ifdef VANGERS_SCRIPTING
				if (rejection.operation == 1 && rejection.client_seq != 0) {
					if (vangers::script::LiveScriptSession *session =
							uvsLiveScriptingSession()) {
						vangers::script::LiveNetworkRejection live_rejection;
						live_rejection.client_seq = rejection.client_seq;
						live_rejection.code = rejection.code;
						live_rejection.message = rejection.message;
						session->QueueNetworkRejection(std::move(live_rejection));
					}
				}
#endif
			}
			body_size = 0;
			break;
		}

		case DIRECT_RECEIVING:
			*this > client_ID;
			network_log_printf(
				"IN", "DIRECT_RECEIVING creator=%d body_size=%d", client_ID, event_size - 2
			);
			if (get_byte()) {
				--*this;
				message_dispatcher.receive();
				body_size = 0;
				ignore_event();
			} else {
				body_size = event_size - 2;
			}
			break;

		case HOST_CHANGED:
			body_size = event_size - 1;
			if (event_size == 2) {
				const int host_station = get_byte();
				network_game_is_host = host_station == vangers::legacy::global_station();
				network_log_printf(
					"AUTHORITY",
					"result=host_changed host=%d local=%d is_host=%d",
					host_station,
					vangers::legacy::global_station(),
					network_game_is_host ? 1 : 0
				);
				body_size = 0;
			}
			break;

		default:
			ErrH.Abort("Received unknown axiliary event", XERR_USER, event_ID);
		}
	}
	return event_ID ? event_ID : next_event();
}

void InputEventBuffer::ignore_event() {
	event_ID = 0;
	set(next_event_pointer);
	// std::cout<<"InputEventBuffer::ignore_event
	// next_event_pointer:"<<next_event_pointer<<std::endl;
}
/***********************************************************************
				Some utilites
***********************************************************************/
// Rolls a cancelled connection attempt back to the disconnected state so the
// menu does not keep running a network session that the player abandoned.
void network_rollback_cancelled_connection(
	const char *stage,
	vangers::network::NetworkSessionContext &session
) {
	reset_network_session_state(
		vangers::legacy::network_on(), vangers::legacy::main_socket(), vangers::legacy::events_out(), vangers::legacy::events_in(), vangers::legacy::players_list(), vangers::legacy::my_player_data()
	);
	session.objects.Reset();
	vangers::legacy::events_in().BindObjectStore(&session.objects);
	ResetNetworkGameModeRuntime();
	total_players_data_list_query_pending = 0;
	network_log_printf("CONNECT_CANCEL", "stage=%s", stage);
	network_log_close("connect_cancelled");
}

int connect_to_server(
	ServerFindChain *p,
	vangers::network::NetworkSessionContext &session
) {
	vangers::legacy::events_in().BindObjectStore(&session.objects);
	network_last_connect_error.clear();
	network_log_open(p, "connect_to_server");
	network_log_printf("CONNECT", "server_game_id=%d", p ? p->game_ID : 0);
	p->connect(vangers::legacy::main_socket());
	if (XSocketWasCancelled()) {
		network_rollback_cancelled_connection("connect", session);
		return -1;
	}
	if (vangers::legacy::main_socket().is_open() && identification(vangers::legacy::main_socket())) {
		current_server_addr = *p;

		vangers::legacy::events_out().clear();
		vangers::legacy::events_in().reset();
		network_snapshot_reset("connect_to_server");
		session.objects.Reset();
		ResetNetworkGameModeRuntime();
		if (!SendNetworkModManifest(current_server_addr.game_ID)) {
			network_rollback_cancelled_connection("mod_manifest", session);
			return 0;
		}
		if (!SendNetworkObjectTypes(current_server_addr.game_ID)) {
			network_rollback_cancelled_connection("entity_types", session);
			return 0;
		}

		vangers::legacy::events_out().begin_event(ATTACH_TO_GAME);
		vangers::legacy::events_out() < current_server_addr.game_ID;
		vangers::legacy::events_out().end_body();
		vangers::legacy::events_out().send(1);

		// std::cout<<"ATTACH_TO_GAME_RESPONSE"<<std::endl;
		vangers::legacy::events_in().receive_waiting_for_event(ATTACH_TO_GAME_RESPONSE);
		if (XSocketWasCancelled()) {
			network_rollback_cancelled_connection("attach", session);
			return -1;
		}
		// std::cout<<"[ok]"<<std::endl;
		current_server_addr.game_ID = vangers::legacy::events_in().get_int();
		current_server_addr.configured = vangers::legacy::events_in().get_byte();
		game_birth_time_offset = vangers::legacy::events_in().get_dword();
		vangers::legacy::global_station() = vangers::legacy::events_in().get_byte();
		for (int i = 0; i < 16; i++)
			vangers::legacy::object_id_offsets()[i] = vangers::legacy::events_in().get_word();
		network_log_printf(
			"ATTACH_TO_GAME_RESPONSE",
			"game_id=%d configured=%d game_birth_time=%u GlobalStationID=%d",
			current_server_addr.game_ID,
			current_server_addr.configured,
			game_birth_time_offset,
			vangers::legacy::global_station()
		);
		vangers::legacy::events_in().ignore_event();

		zGameBirthTime = 0;
		if (zserver_version > 1 || SERVER_VERSION > 1) {
			// zMod second network packet, used as a seed for world activity cycles
			vangers::legacy::events_in().receive_waiting_for_event(zTIME_RESPONSE);
			if (XSocketWasCancelled()) {
				network_rollback_cancelled_connection("ztime", session);
				return -1;
			}
			zGameBirthTime = vangers::legacy::events_in().get_int();
			vangers::legacy::events_in().ignore_event();
		}

		vangers::legacy::network_on() = 1;
		number_of_reconnection_attempt = 5;
		network_log_printf(
			"CONNECT_OK",
			"game_id=%d configured=%d GlobalStationID=%d CurrentWorld=%d",
			current_server_addr.game_ID,
			current_server_addr.configured,
			vangers::legacy::global_station(),
			vangers::legacy::current_world()
		);

		return vangers::legacy::global_station();
	}
	if (XSocketWasCancelled()) {
		network_rollback_cancelled_connection("handshake", session);
		return -1;
	}
	vangers::legacy::network_on() = 0;
	network_log_printf("CONNECT_FAIL", "socket_alive=%d", vangers::legacy::main_socket().is_open());
	if (!vangers::legacy::main_socket().is_open())
		network_log_printf("SOCKET_CLOSED", "reason=connect_failed");
	network_log_close("connect_failed");
	return 0;
}
int restore_connection() {
	if (vangers::legacy::main_socket().is_open())
		return 1;
	// std::cout<<"restore_connection:Connection lost"<<std::endl;
	DOUT("Connection lost");
	network_log_printf("RECONNECT_START", "attempts_left=%d", number_of_reconnection_attempt);
	current_server_addr.connect(vangers::legacy::main_socket());
	if (!vangers::legacy::main_socket() || !identification(vangers::legacy::main_socket())) {
		vangers::legacy::main_socket().close();
		network_log_printf(
			"SOCKET_CLOSED", "reason=reconnect_failed stage=connect_or_identification"
		);
		network_log_printf(
			"RECONNECT_FAIL",
			"stage=connect_or_identification attempts_left=%d",
			number_of_reconnection_attempt
		);
		if (number_of_reconnection_attempt-- <= 0) {
			if (lang() == RUSSIAN) {
				ErrH.Abort("Не могу восстановить соединение с Сервером");
			} else {
				ErrH.Abort("Unable to restore connection to Server");
			}
		}
		return 0;
	}
	vangers::legacy::events_out().clear();
	vangers::legacy::events_in().reset();
	if (!SendNetworkModManifest(current_server_addr.game_ID)) {
		vangers::legacy::main_socket().close();
		network_log_printf(
			"SOCKET_CLOSED",
			"reason=reconnect_failed stage=mod_manifest"
		);
		network_log_printf("RECONNECT_FAIL", "stage=mod_manifest");
		return 0;
	}
	if (!SendNetworkObjectTypes(current_server_addr.game_ID)) {
		vangers::legacy::main_socket().close();
		network_log_printf(
			"SOCKET_CLOSED",
			"reason=reconnect_failed stage=entity_types"
		);
		network_log_printf("RECONNECT_FAIL", "stage=entity_types");
		return 0;
	}
	vangers::legacy::events_out().begin_event(RESTORE_CONNECTION);
	vangers::legacy::events_out() < current_server_addr.game_ID < (unsigned char)vangers::legacy::global_station();
	vangers::legacy::events_out().end_body();
	vangers::legacy::events_out().send(1);
	int got = vangers::legacy::events_in().receive_waiting_for_event(RESTORE_CONNECTION_RESPONSE);
	if (got != RESTORE_CONNECTION_RESPONSE) {
		vangers::legacy::main_socket().close();
		network_log_printf("SOCKET_CLOSED", "reason=reconnect_failed stage=wait_response");
		network_log_printf("RECONNECT_FAIL", "stage=wait_response got=%s", network_event_name(got));
		return 0;
	}
	if (vangers::legacy::events_in().current_body_size() < 1)
		ErrH.Abort("Bad RESTORE_CONNECTION_RESPONSE", XERR_USER, vangers::legacy::events_in().current_body_size());
	int resp = vangers::legacy::events_in().get_byte();
	vangers::legacy::events_in().ignore_event();
	if (!resp) {
		vangers::legacy::main_socket().close();
		network_log_printf("SOCKET_CLOSED", "reason=reconnect_failed stage=server_refused");
		network_log_printf("RESTORE_CONNECTION_RESPONSE", "status=%d", resp);
		network_log_printf("RECONNECT_FAIL", "stage=server_refused");
		return 0;
	}
	number_of_reconnection_attempt = 5;
	DOUT1("Connection restore", resp);
	network_log_printf("RESTORE_CONNECTION_RESPONSE", "status=%d", resp);
	network_log_printf(
		"RECONNECT_OK",
		"game_id=%d GlobalStationID=%d CurrentWorld=%d",
		current_server_addr.game_ID,
		vangers::legacy::global_station(),
		vangers::legacy::current_world()
	);
	return resp;
}
void disconnect_from_server(vangers::network::NetworkSessionContext &session) {
	network_log_printf("CLOSE_SOCKET", "reason=disconnect_from_server");
	vangers::legacy::events_out().send_simple_query(CLOSE_SOCKET);
	vangers::legacy::main_socket().flush(1000);
	vangers::legacy::main_socket().close();
	network_log_printf("SOCKET_CLOSED", "reason=disconnect_from_server");
	vangers::legacy::events_out().clear();
	vangers::legacy::events_in().reset();
	session.objects.Reset();
	vangers::legacy::events_in().BindObjectStore(&session.objects);
	ResetNetworkGameModeRuntime();
	network_log_close("disconnect_from_server");
}
bool set_time_by_server(int n_measures) {
	int i;
	int t0, T1, t2;
	double tau = 0;
	double dtau, dtau2 = 0;
	for (i = 0; i < n_measures; i++) {
		// zmod
		z_time_init();
		vangers::legacy::events_out().send_simple_query(SERVER_TIME_QUERY);
		if (vangers::legacy::events_in().receive_waiting_for_event(SERVER_TIME) != SERVER_TIME)
			return false;
		t0 = vangers::legacy::events_in().current_time();
		vangers::legacy::events_in().ignore_event();
		T1 = GLOBAL_CLOCK();

		// zmod
		z_time_init();
		vangers::legacy::events_out().send_simple_query(SERVER_TIME_QUERY);
		if (vangers::legacy::events_in().receive_waiting_for_event(SERVER_TIME) != SERVER_TIME)
			return false;
		t2 = vangers::legacy::events_in().current_time();
		vangers::legacy::events_in().ignore_event();
		dtau = T1 - (t2 + t0) / 2;
		tau += dtau;
		dtau2 += sqr(dtau);
		response_time += t2 - t0;
	}
	double N = n_measures;
	global_clock_tau += round(tau /= N);
	response_time /= N * 256.;
	average_lag = round(response_time * 1000);
	time_synchronization_sigma = sqrt((dtau2 - N * sqr(tau)) / N / (N - 1)) / 256.;
	std::cout << "set_time_by_server time_synchronization_sigma:" << time_synchronization_sigma
			  << " average_lag:" << average_lag << " t2:" << t2 << std::endl;
	network_log_printf(
		"LAG",
		"set_time_by_server measures=%d average_lag=%d response_time=%.6f sigma=%.6f",
		n_measures,
		average_lag,
		response_time,
		time_synchronization_sigma
	);
	return true;
}
int set_world(int world, int world_y_size) // znfo - send set_world event
{
	network_snapshot_wait_for_world(world, "set_world_request");
	vangers::legacy::events_out().set_world(world, world_y_size);
	vangers::legacy::events_out().send(1);
	int got = vangers::legacy::events_in().receive_waiting_for_event(SET_WORLD_RESPONSE);
	if (got != SET_WORLD_RESPONSE) {
		network_log_printf(
			"SET_WORLD_RESPONSE",
			"requested_world=%d got=%s status=missing",
			world,
			network_event_name(got)
		);
		if (lang() == RUSSIAN) {
			ErrH.Abort("Сервер не отвечает", XERR_USER, SET_WORLD_RESPONSE);
		} else {
			ErrH.Abort("Time out of Server's response receiving", XERR_USER, SET_WORLD_RESPONSE);
		}
	}
	if (vangers::legacy::events_in().current_body_size() < 2)
		ErrH.Abort("Bad SET_WORLD_RESPONSE", XERR_USER, vangers::legacy::events_in().current_body_size());
	int resp_world = vangers::legacy::events_in().get_byte();
	int resp_status = vangers::legacy::events_in().get_byte();
	if (resp_world != world)
		ErrH.Abort("Incorrect SET_WORLD_RESPONSE", XERR_USER, resp_world);
	vangers::legacy::events_in().ignore_event();
	set_world_status = resp_status;
	enable_transferring = 1;
	network_log_printf(
		"SET_WORLD_RESPONSE",
		"requested_world=%d response_world=%d status=%d",
		world,
		resp_world,
		resp_status
	);
	network_log_printf(
		"CONTEXT",
		"enable_transferring changed value=%d CurrentWorld=%d",
		enable_transferring,
		vangers::legacy::current_world()
	);
	lag_averaging_t0.clear();
	return resp_status;
}
void leave_world() {
	network_log_printf("OUT", "LEAVE_WORLD");
	vangers::legacy::events_out().send_simple_query(LEAVE_WORLD);
	enable_transferring = 0;
	network_snapshot_reset("leave_world");
	network_log_printf(
		"CONTEXT",
		"enable_transferring changed value=%d CurrentWorld=%d",
		enable_transferring,
		vangers::legacy::current_world()
	);
}
bool total_players_data_list_query() {
	total_players_data_list_query_pending = 1;
	total_players_data_list_query_last_time = SDL_GetTicks();
	network_log_printf("OUT", "TOTAL_PLAYERS_DATA_QUERY blocking=1");
	vangers::legacy::events_out().send_simple_query(TOTAL_PLAYERS_DATA_QUERY);
	const int received = vangers::legacy::events_in().receive_waiting_for_event(TOTAL_LIST_OF_PLAYERS_DATA);
	if (!process_total_players_response(
			received, vangers::legacy::events_in(), vangers::legacy::players_list(), vangers::legacy::global_station(), vangers::legacy::my_player_data()
		)) {
		// Cancelled or failed before a complete response arrived. The input
		// buffer has been reset, so parsing it would read stale/partial data.
		total_players_data_list_query_pending = 0;
		network_log_printf("WAIT", "TOTAL_LIST_OF_PLAYERS_DATA result=not_received");
		return false;
	}
	vangers::legacy::events_in().ignore_event();
	total_players_data_list_query_pending = 0;
	return true;
}

void request_total_players_data_list_query_async() {
	Uint64 now = SDL_GetTicks();
	if (total_players_data_list_query_pending &&
		now - total_players_data_list_query_last_time < TOTAL_PLAYERS_DATA_LIST_QUERY_RETRY_MS)
		return;

	total_players_data_list_query_pending = 1;
	total_players_data_list_query_last_time = now;
	network_log_printf("OUT", "TOTAL_PLAYERS_DATA_QUERY blocking=0");
	vangers::legacy::events_out().send_simple_query(TOTAL_PLAYERS_DATA_QUERY);
}
void send_player_body(PlayerBody &body) {
	if (vangers::legacy::my_player_data())
		vangers::legacy::my_player_data()->body = body;
	vangers::legacy::events_out().set_player_body(body);
	vangers::legacy::events_out().send(1);
}

void network_analysis(XBuffer &out, int integral) {
	out.init();
	out.SetDigits(3);
	out < "Network's Statistics\n";
	out < (!non_blocking_mode ? "Blocking send()\n" : "Non-blocking send()\n");
#ifdef EVENTS_LOG
	out < "Net events is being logged\n";
#endif
	out < "Set world status: " <= set_world_status < "\n";
	out < "Players:\n";
	PlayerData *p = vangers::legacy::players_list().first();
	while (p) {
		out <= p->client_ID < "\ts:" <= p->status < "\tw:" <= p->world < "\tx:" <= p->x < "\ty:" <=
			p->y < "\tk:" <= p->body.kills < "\td:" <= p->body.deaths < "\t";
		if (p->name)
			out < p->name < "\t";
		out < "\n";
		p = p->next;
	}

	out < "Chat:\n";
	MessageElement *pm = message_dispatcher.last();
	while (pm) {
		out < pm->message < "\n";
		if (pm == message_dispatcher.first())
			break;
		pm = (MessageElement *)pm->prev;
	}

	if (!integral) {
		double dt = (double)(SDL_GetTicks() - network_clock) / 1000;
		double df = frame - network_frame;
		out < "Rate: " <= df / dt < " FPS\n";
		out < "Time synchronization, lag: " <= response_time < " Sec,  Sigma: " <=
			time_synchronization_sigma < " Sec\n";
		// out < "Average lag of events (C->S->C): " <= (double)delay_time/(delay_time_counter*256)
		// < " Sec\n";
		out < "Average lag of events (C->S->C): " <= average_lag < " mSec\n";
		out < "Send:  " <= round(n_sended_events / dt) < " EPS,  " <= round(n_sended_bytes / dt) <
			" BPS,  " <= round(n_sended_events / df) < " EPF,  " <= round(n_sended_bytes / df) <
			" BPF\n";
		out < "Receive: " <= round(n_received_events / dt) < " EPS,  " <=
			round(n_received_bytes / dt) < " BPS,  " <= round(n_received_events / df) < " EPF,  " <=
			round(n_received_bytes / df) < " BPF\n";
		out < "Total send: " <= n_sended_bytes_global < "\n";
		out < "Total receive: " <= n_received_bytes_global < "\n";

		if (now_unsent_size)
			out < "Unsent size: " <= now_unsent_size < "\n";

		network_clock = SDL_GetTicks();
		network_frame = frame;
		n_sended_events_global += n_sended_events;
		n_sended_bytes_global += n_sended_bytes;
		n_received_events_global += n_received_events;
		n_received_bytes_global += n_received_bytes;
		delay_time_global += delay_time;
		delay_time_counter_global += delay_time_counter;
		if (global_unsent_size < now_unsent_size)
			global_unsent_size = now_unsent_size;
		now_unsent_size = n_sended_events = n_sended_bytes = n_received_events = n_received_bytes =
			delay_time = delay_time_counter = 0;
	} else {
		out < "Frames: " <= frame < "\n";
		out < "Time: " <= (double)GLOBAL_CLOCK() / 256. < " sec\n";
		double dt = (double)(SDL_GetTicks() - network_clock_global) / 1000;
		double df = frame - network_frame_global;
		out < "Rate: " <= df / dt < " FPS\n";
		out < "Time synchronization, lag: " <= response_time < " Sec,  Sigma: " <=
			time_synchronization_sigma < " Sec\n";
		// out < "Average delay of events (C->S->C): " <=
		// (double)delay_time_global/(delay_time_counter_global*256) < " Sec\n";
		out < "Average lag of events (C->S->C): " <= average_lag < " mSec\n";
		out < "Send:   " <= n_sended_events_global / dt < " EPS,  " <= n_sended_bytes_global / dt <
			" BPS,  " <= n_sended_events_global / df < " EPF,  " <= n_sended_bytes_global / df <
			" BPF\n";
		out < "Receive: " <= n_received_events_global / dt < " EPS,  " <=
			n_received_bytes_global / dt < " BPS,  " <= n_received_events_global / df < " EPF,  " <=
			n_received_bytes_global / df < " BPF\n";
		if (global_unsent_size)
			out < "Global unsent size: " <= global_unsent_size < "\n";
	}

	// zmod
	out < "\n";
	out < "zTime: " <= z_time < " / " <= z_time_avg < "\n";
	// #ifdef ZMOD_BETA
	//	out < "zCycle		: " <= zMod_cycle < "\n";
	//	out < "zFlood		: " <= zMod_flood_level_delta < "\n";
	//	out < "zBirthTime	: " <= zGameBirthTime < "\n";
	//	out < "InitialRND	: " <= (unsigned int)my_server_data.InitialRND < "\n";
	// #endif

	if (!network_clock_global) {
		network_clock_global = SDL_GetTicks();
		network_frame_global = frame;
		n_sended_events_global = n_sended_bytes_global = n_received_events_global =
			n_received_bytes_global = delay_time_global = 0;
	}
}
void short_network_analysis(XBuffer &out) {
	out.init();
	out.SetDigits(3);
	out < "Network's Statistics\n";
	out < "Time synchronization lag: " <= response_time < " Sec\n";
	out < "Time synchronization sigma: " <= time_synchronization_sigma < " Sec\n";
	double dt = (double)(SDL_GetTicks() - network_clock) / 1000;
	double df = frame - network_frame;
	out < (vangers::legacy::main_socket().is_open() ? "Connection ok\n" : "Connection lost\n");
	out < "Rate: " <= df / dt < " FPS\n";
	// if(delay_time_counter)
	// out < "Average lag of events (C->S->C): " <= (double)delay_time/(delay_time_counter*256) < "
	// Sec\n";
	out < "Average lag of events (C->S->C): " <= average_lag < " mSec\n";
	out < "Send:  " <= round(n_sended_bytes / dt) < " BPS\n";
	out < "Receive: " <= round(n_received_bytes / dt) < " BPS\n";
	out < "Total send: " <= n_sended_bytes_global < "\n";
	out < "Total receive: " <= n_received_bytes_global < "\n";
	if (now_unsent_size)
		out < "Unsent size: " <= now_unsent_size < "\n";

	// zmod
	out < "\n";
	out < "zTime: " <= z_time < " / " <= z_time_avg < "\n";
	// #ifdef ZMOD_BETA
	//	out < "zCycle		: " <= zMod_cycle < "\n";
	//	out < "zFlood		: " <= zMod_flood_level_delta < "\n";
	//	out < "zBirthTime	: " <= zGameBirthTime < "\n";
	//	out < "InitialRND	: " <= (unsigned int)my_server_data.InitialRND < "\n";
	// #endif

	network_clock = SDL_GetTicks();
	network_frame = frame;
	n_sended_events_global += n_sended_events;
	n_sended_bytes_global += n_sended_bytes;
	n_received_events_global += n_received_events;
	n_received_bytes_global += n_received_bytes;
	delay_time_global += delay_time;
	delay_time_counter_global += delay_time_counter;
	if (global_unsent_size < now_unsent_size)
		global_unsent_size = now_unsent_size;
	now_unsent_size = n_sended_events = n_sended_bytes = n_received_events = n_received_bytes =
		delay_time = delay_time_counter = 0;

	if (!network_clock_global) {
		network_clock_global = SDL_GetTicks();
		network_frame_global = frame;
		n_sended_events_global = n_sended_bytes_global = n_received_events_global =
			n_received_bytes_global = delay_time_global = 0;
	}
}

void delay(int msec) {
	START_TIMER(msec);
	while (CHECK_TIMER())
		;
}

/***********************************************************************
				Server's Data
***********************************************************************/
ServerData::ServerData() {
	time_t _time_;
	InitialRND = (time(&_time_) | 1) * 6386891;
	///	InitialRND = 83838383;
	GameType = PASSEMBLOSS; // VAN_WAR; //zmod beta
}
// zmod
int is_current_server_configured(
	char *name,
	ServerData *data,
	zServerData *zdata,
	vangers::network::NetworkSessionContext &session
) {
	if (current_server_addr.configured) {
		vangers::legacy::events_out().send_simple_query(GET_GAME_DATA);
		const int received = vangers::legacy::events_in().receive_waiting_for_event(GAME_DATA_RESPONSE);
		if (XSocketWasCancelled()) {
			network_rollback_cancelled_connection("config_check", session);
			return -1;
		}
		if (received) {
			if (vangers::legacy::events_in().current_body_size()) {
				vangers::legacy::events_in() > name;
				vangers::legacy::events_in().read(data, sizeof(ServerData));
				MP_GAME = data->GameType;
				vangers::legacy::events_in().ignore_event();
				//---------------------------zMod fixed net packet zGAME_DATA_RESPONSE
				if (zserver_version > 1) {
					const int zreceived = vangers::legacy::events_in().receive_waiting_for_event(zGAME_DATA_RESPONSE);
					if (XSocketWasCancelled()) {
						network_rollback_cancelled_connection("config_response", session);
						return -1;
					}
					if (zreceived) {
						if (vangers::legacy::events_in().current_body_size()) {
							zdata->mod_id = vangers::legacy::events_in().get_byte();
							vangers::legacy::events_in().ignore_event();
							if (!VerifyNetworkGameSettings()) {
								network_rollback_cancelled_connection("game_config", session);
								return -1;
							}
							return 1;
						}
						vangers::legacy::events_in().ignore_event();
						return 0;
					}
				}
				//---------------------------zMod net packet zGAME_DATA_RESPONSE
				if (!VerifyNetworkGameSettings()) {
					network_rollback_cancelled_connection("game_config", session);
					return -1;
				}
				return 1;
			}
			vangers::legacy::events_in().ignore_event();
			return 0;
		}
	}
	return 0;
}
// zmod
int send_server_data(
	char *name,
	ServerData *data,
	zServerData *zdata,
	vangers::network::NetworkSessionContext &session
) {
	MP_GAME = data->GameType;
	network_game_is_host = false;
	if (current_server_addr.configured) {
		vangers::legacy::events_out().send_simple_query(GET_GAME_DATA);
		const int received = vangers::legacy::events_in().receive_waiting_for_event(GAME_DATA_RESPONSE);
		if (XSocketWasCancelled()) {
			network_rollback_cancelled_connection("config_send", session);
			return -1;
		}
		if (received) {
			if (vangers::legacy::events_in().current_body_size()) {
				vangers::legacy::events_in() > name;
				vangers::legacy::events_in().read(data, sizeof(ServerData));
				MP_GAME = data->GameType;
				vangers::legacy::events_in().ignore_event();
				//---------------------------zMod fixed net packet zGAME_DATA_RESPONSE
				if (zserver_version > 1) {
					const int zreceived = vangers::legacy::events_in().receive_waiting_for_event(zGAME_DATA_RESPONSE);
					if (XSocketWasCancelled()) {
						network_rollback_cancelled_connection("config_response", session);
						return -1;
					}
					if (zreceived) {
						if (vangers::legacy::events_in().current_body_size()) {
							zdata->mod_id = vangers::legacy::events_in().get_byte();
							vangers::legacy::events_in().ignore_event();
							if (!VerifyNetworkGameSettings()) {
								network_rollback_cancelled_connection("game_config", session);
								return -1;
							}
							return 1;
						}
						vangers::legacy::events_in().ignore_event();
						return 0;
					}
				}
				//---------------------------zMod net packet zGAME_DATA_RESPONSE
				if (!VerifyNetworkGameSettings()) {
					network_rollback_cancelled_connection("game_config", session);
					return -1;
				}
				return 0; // zmod - MAYBE NOT NEEDED
			}
			vangers::legacy::events_in().ignore_event();
		}
		return 0;
	}

	vangers::legacy::events_out().begin_server_data();
	vangers::legacy::events_out() < name < char(0);
	vangers::legacy::events_out().write(data, sizeof(ServerData));
	if (const vangers::script::GameModeDefinition *mode = ActiveNetworkGameMode()) {
		if (!server_supports_game_config) {
			network_last_connect_error =
				"The server does not support mod game modes. Update the server.";
			network_rollback_cancelled_connection("game_config_unsupported", session);
			return -1;
		}
		const vangers::network::NetworkGameSettings config = BuildLocalNetworkGameSettings();
		if (config.mode_name != mode->name) {
			network_rollback_cancelled_connection("game_config_build", session);
			return -1;
		}
		const std::vector<std::uint8_t> payload =
			vangers::network::SerializeNetworkGameSettings(config);
		if (payload.empty()) {
			network_last_connect_error = "Unable to encode the game configuration.";
			network_rollback_cancelled_connection("game_config_encode", session);
			return -1;
		}
		vangers::legacy::events_out().write(payload.data(), static_cast<unsigned int>(payload.size()));
		network_log_printf(
			"GAME_CONFIG",
			"result=outgoing mode=%s hash=%llu settings=%d slots=%d",
			config.mode_name.c_str(),
			static_cast<unsigned long long>(config.rules_hash),
			static_cast<int>(config.settings_values.size()),
			static_cast<int>(config.slots.size())
		);
		network_game_is_host = true;
	}
	vangers::legacy::events_out().end_body();
	vangers::legacy::events_out().send_simple_query(GET_GAME_DATA);
	const int received = vangers::legacy::events_in().receive_waiting_for_event(GAME_DATA_RESPONSE);
	if (XSocketWasCancelled()) {
		network_rollback_cancelled_connection("config_send", session);
		return -1;
	}
	if (!received || !vangers::legacy::events_in().current_body_size())
		ErrH.Abort("Network error: unable to configure server");
	char name_tmp[256];
	ServerData data_tmp;
	vangers::legacy::events_in() > name_tmp;
	vangers::legacy::events_in().read(&data_tmp, sizeof(ServerData));
	vangers::legacy::events_in().ignore_event();
	//---------------------------zMod fixed net packet zGAME_DATA_RESPONSE
	if (zserver_version > 1) {
		const int zreceived = vangers::legacy::events_in().receive_waiting_for_event(zGAME_DATA_RESPONSE);
		if (XSocketWasCancelled()) {
			network_rollback_cancelled_connection("config_send", session);
			return -1;
		}
		if (!zreceived || !vangers::legacy::events_in().current_body_size())
			ErrH.Abort("Network error: unable to configure server");
		zdata->mod_id = vangers::legacy::events_in().get_byte();
		vangers::legacy::events_in().ignore_event();
	}
	//---------------------------zMod net packet zGAME_DATA_RESPONSE
	if (!VerifyNetworkGameSettings()) {
		network_rollback_cancelled_connection("game_config", session);
		return -1;
	}
	current_server_addr.configured = 1;
	if (strcmp(name, name_tmp) || memcmp(data, &data_tmp, sizeof(ServerData))) {
		strcpy(name, name_tmp);
		memcpy(data, &data_tmp, sizeof(ServerData));
		return 0;
	}
	return 1;
}
void void_network_quant() {
	vangers::legacy::events_in().receive();
	while (vangers::legacy::events_in().current_event()) {
		vangers::legacy::events_in().ignore_event();
		vangers::legacy::events_in().next_event();
	}
}
/*******************************************************************************
				Player's List
*******************************************************************************/
PlayerData *PlayersList::find_any(int client_id) {
	PlayerData *p = first();
	while (p) {
		if (p->client_ID == client_id)
			return p;
		p = p->next;
	}
	return NULL;
}

PlayerData *PlayersList::find(int client_id) {
	PlayerData *p = first();
	while (p) {
		if (p->client_ID == client_id && p->status != FINISHED_STATUS) {
			return p;
		}
		p = p->next;
	}
	p = new PlayerData(client_id);
	append(p);
	return p;
}

static void assign_player_name(PlayerData *p, const char *name) {
	if (!p->name) {
		p->name = new char[strlen(name) + 1];
		strcpy(p->name, name);
	} else {
		if (strcmp(p->name, name)) {
			delete[] p->name;
			p->name = new char[strlen(name) + 1];
			strcpy(p->name, name);
		}
	}
}

void PlayersList::single_parsing(int event_ID) {
	PlayerData *p = find(vangers::legacy::events_in().get_byte());
	switch (event_ID) {
	case PLAYERS_NAME: {
		char name[257];
		vangers::legacy::events_in() > name;
		assign_player_name(p, name);
	} break;
	case PLAYERS_POSITION:
		p->x = vangers::legacy::events_in().get_short();
		p->y = vangers::legacy::events_in().get_short();
		break;
	case PLAYERS_WORLD:
		p->world = vangers::legacy::events_in().get_byte();
		break;
	case PLAYERS_STATUS:
		p->status = vangers::legacy::events_in().get_byte();
		if (p->status == FINISHED_STATUS)
			PLAYER_REMOVAL_EVENT(p);
		break;
	case PLAYERS_DATA:
		vangers::legacy::events_in().read(&(p->body), sizeof(PlayerBody));
		break;
	case PLAYERS_RATING:
		p->body.rating = (float)vangers::legacy::events_in().get_float();
		break;
	}
}
unsigned int PlayersList::get_team_mask(int color) {
	unsigned int mask = 0;
	PlayerData *p = first();
	while (p) {
		if (p->body.color == color && p->status != FINISHED_STATUS)
			mask |= 1 << (p->client_ID - 1);
		p = p->next;
	}
	return mask;
}
void PlayersList::merge_total_body_query() {
	unsigned char client_ID, status, world;
	short x, y;
	char name[257];
	PlayerBody body;
	PlayerData *p;
	PlayerData *current_player_data = NULL;
	int num = vangers::legacy::events_in().get_byte();

	p = first();
	while (p) {
		p->GamingFlag = 0;
		p = (PlayerData *)(p->next);
	}

	for (int i = 0; i < num; i++) {
		vangers::legacy::events_in() > client_ID > status > world > x > y > name;
		vangers::legacy::events_in().read(&body, sizeof(PlayerBody));

		p = NULL;
		if (status != FINISHED_STATUS) {
			PlayerData *n = first();
			while (n) {
				if (!n->GamingFlag && n->client_ID == client_ID && n->status != FINISHED_STATUS) {
					p = n;
					break;
				}
				n = (PlayerData *)(n->next);
			}
		} else {
			PlayerData *candidate = NULL;
			PlayerData *n = first();
			while (n) {
				if (!n->GamingFlag && n->client_ID == client_ID) {
					if (n->status == FINISHED_STATUS) {
						p = n;
						break;
					}
					if (!candidate)
						candidate = n;
				}
				n = (PlayerData *)(n->next);
			}
			if (!p)
				p = candidate;
		}

		if (!p) {
			p = new PlayerData(client_ID);
			append(p);
		}

		int prev_status = p->status;
		p->GamingFlag = 1;
		p->status = status;
		p->world = world;
		p->x = x;
		p->y = y;
		assign_player_name(p, name);
		p->body = body;

		if (prev_status != FINISHED_STATUS && p->status == FINISHED_STATUS)
			PLAYER_REMOVAL_EVENT(p);

		if (p->client_ID == vangers::legacy::global_station()) {
			if (p->status != FINISHED_STATUS || !current_player_data)
				current_player_data = p;
		}
	}

	if (current_player_data)
		vangers::legacy::my_player_data() = current_player_data;

	total_players_data_list_query_pending = 0;
}

/*******************************************************************************
			Chat Tool
*******************************************************************************/
MessageElement::MessageElement(const char *player_name, char *msg, int col) {
	message = new char[strlen(player_name) + strlen(msg) + 3];
	strcpy(message, player_name);
	strcat(message, ": ");
	strcat(message, msg);
	color = col;
	// zmod
	time = SDL_GetTicks();
}

void MessageDispatcher::send(char *message, int mode, int parameter) {
	unsigned int cors;
	switch (mode) {
	case MESSAGE_FOR_ALL:
		cors = 0xffffffff & ~(1 << (vangers::legacy::global_station() - 1));
		break;
	case MESSAGE_FOR_TEAM:
		cors = vangers::legacy::players_list().get_team_mask(parameter) & ~(1 << (vangers::legacy::global_station() - 1));
		break;
	case MESSAGE_FOR_PLAYER:
		cors = 1 << (parameter - 1);
		break;
	}
	vangers::legacy::events_out().begin_direct_send(cors);
	vangers::legacy::events_out() < message < char(0);
	vangers::legacy::events_out().end_body();
	vangers::legacy::events_out().send(1);

	MessageElement *p = new MessageElement(CurPlayerName, message, vangers::legacy::my_player_body().color);
	AddElement(p);
	if (ListSize > max_number_of_messages) {
		RemoveElement(p = first());
		delete p;
	}
	// zmod
	new_messages = 1;
}

void IncomingChatMessage(void);
void MessageDispatcher::receive() {
	char msg[512];
	vangers::legacy::events_in() > msg;
	PlayerData *p = vangers::legacy::players_list().find(vangers::legacy::events_in().current_creator());
	MessageElement *pm = new MessageElement(p ? p->name : (char *)"Unknown", msg, p->body.color);
	AddElement(pm);
	if (ListSize > max_number_of_messages) {
		RemoveElement(pm = first());
		delete pm;
	}
#ifdef _ROAD_
	SOUND_BEEP();
	// zmod
	// IncomingChatMessage();
#endif
	// zmod
	new_messages = 1;
}

/********************************************************************
		Top List
********************************************************************/
RatingData::RatingData(char *_name, float _rating) {
	name = new char[strlen(_name) + 1];
	strcpy(name, _name);
	rating = _rating;
	next = prev = 0;
	list = 0;
}
RatingData::~RatingData() {
	delete name;
}
TopList::TopList(int MP_game) {
	vangers::legacy::events_out().send_simple_query(TOP_LIST_QUERY, MP_game);
	vangers::legacy::events_in().receive_waiting_for_event(TOP_LIST_RESPONSE);
	char name[257];
	float rating;
	RatingData *p;
	vangers::legacy::events_in().get_byte();
	int num = vangers::legacy::events_in().get_byte();
	while (num--) {
		vangers::legacy::events_in() > name > rating;
		p = new RatingData(name, rating);
		append(p);
	}
	vangers::legacy::events_in().ignore_event();
}
TopList::~TopList() {
	delete_all();
}
/********************************************************************
	Network's Monitoring
********************************************************************/
#ifdef _FOUT_
double _sigma_;
double single_measurement(int size, int delay, int N) {
	static unsigned char buffer[16000];
	Uint64 time = 0;
	int sent = 0;
	int recv = 0;
	Uint32 recv_time;
	double sum_time = 0;
	double sum_time2 = 0;
	XCon < "Measurement: " <= size < "\t" <= delay < "\t" <= N < "\n";
	if ((size -= 8) < 0)
		size = 0;
	for (; recv < N;) {
		if (time < SDL_GetTicks()) {
			vangers::legacy::events_out().begin_direct_send(1 << vangers::legacy::global_station() - 1);
			vangers::legacy::events_out() < char(0) < static_cast<Uint32>(SDL_GetTicks());
			vangers::legacy::events_out().write(buffer, size);
			vangers::legacy::events_out().end_body();
			vangers::legacy::events_out().send(1);
			time = SDL_GetTicks() + delay;
			sent++;
		}
		vangers::legacy::events_in().receive();
		while (vangers::legacy::events_in().current_event()) {
			if (vangers::legacy::events_in().current_event() == DIRECT_RECEIVING) {
				vangers::legacy::events_in() > recv_time;
				const Uint32 elapsed = static_cast<Uint32>(SDL_GetTicks()) - recv_time;
				sum_time += elapsed;
				sum_time2 += sqr(static_cast<double>(elapsed));
				recv++;
			}
			vangers::legacy::events_in().ignore_event();
		}
		XCon <= sent < "\t" <= recv < "\r";
	}
	double avr_time = sum_time / N;
	_sigma_ = sqrt((sum_time2 - N * sqr(avr_time)) / (N * (N - 1)));
	XCon < "\nResult: " <= avr_time < "\t" <= _sigma_ < "\n";
	fout < "Measurement: " <= size < "\t" <= delay < "\t" <= N < "\n";
	fout < "\nResult: " <= avr_time < "\t" <= _sigma_ < "\n";
	return avr_time;
}
void monitoring_of_size() {
	single_measurement(8, 1000, 200);
	single_measurement(50, 1000, 200);
	single_measurement(150, 1000, 200);
	single_measurement(400, 1000, 200);
	single_measurement(1000, 1000, 200);

	single_measurement(400, 200, 200);
	single_measurement(400, 800, 200);
	single_measurement(400, 1600, 200);
	single_measurement(400, 3000, 200);
}
#endif

int calc_CRC(unsigned char *p, int size) {
	int VAL = 276859467;
	int sum = 0;
	while (size-- > 0) {
		sum += VAL ^ *(p++);
		VAL ^= VAL >> 3;
		VAL ^= VAL << 28;
		VAL &= 0x7FFFFFFF;
	}
	return sum;
}
struct MemTestBlock {
	int size;
	unsigned char *ptr;
	int CRC;
	MemTestBlock *next;
	MemTestBlock *prev;
	XTList<MemTestBlock> *list;

	MemTestBlock(unsigned char *p, int _size, int _CRC) {
		ptr = p;
		size = _size;
		CRC = _CRC;
		next = prev = 0;
		list = 0;
	}
};

XTList<MemTestBlock> mem_test_list;

int test_block(unsigned char *ptr, int size) {
	int CRC = calc_CRC(ptr, size);
	MemTestBlock *p = mem_test_list.first();
	while (p) {
		if (ptr == p->ptr && size == p->size)
			return CRC != p->CRC;
		p = p->next;
	}
	mem_test_list.append(new MemTestBlock(ptr, size, CRC));
	return 0;
}

//===================================================================================
