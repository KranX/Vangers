#include "legacy_state.h"

#include "../global.h"
#include "../network.h"

namespace vangers::legacy {

XSocket &main_socket() {
	static XSocket socket;
	return socket;
}

InputEventBuffer &events_in() {
	static InputEventBuffer buffer(128000);
	return buffer;
}

OutputEventBuffer &events_out() {
	static OutputEventBuffer buffer(256000);
	return buffer;
}

PlayerBody &my_player_body() {
	static PlayerBody body;
	return body;
}

PlayerData *&my_player_data() {
	static PlayerData *data = nullptr;
	return data;
}

PlayersList &players_list() {
	static PlayersList list;
	return list;
}

ServerData &my_server_data() {
	static ServerData data;
	return data;
}

int (&object_id_offsets())[16] {
	static int offsets[16] = {};
	return offsets;
}

int &stuff_id_offsets() {
	static int offset = 0;
	return offset;
}

} // namespace vangers::legacy
