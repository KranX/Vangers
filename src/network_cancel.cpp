#include "network_cancel.h"
#include "text/network_text.h"

#include <cstdint>
#include <cstring>
#include <string_view>

PlayerData::PlayerData(int client_id) {
	client_ID = client_id;
	status = 0;
	x = y = 0;
	world = 0;
	GamingFlag = 0;
	next = prev = 0;
	list = 0;
	CreatePlayerFlag = 0;
	LastDestroyedNetID = 0;
	uvsPoint = NULL;
	for (int i = 0; i < MAX_ACTIVE_SLOT; i++) {
		SlotNetID[i] = 0;
		SlotStuffNetID[i] = 0;
		SlotFireCount[i] = 0;
	}
}

void PlayerData::register_chat_name(std::string value) {
	static std::uint64_t last_identity = 0;
	name = std::move(value);
	chat_identity = name.empty() ? 0 : ++last_identity;
}

InputEventBuffer::InputEventBuffer(unsigned int size): XBuffer(size) {
	reset();
}

void InputEventBuffer::reset() {
	next_event_pointer = 0;
	filled_size = 0;
	offset = 0;
	event_ID = 0;
	client_ID = 0;
	item_state = 0;
	item_previous_ID = 0;
	item_removed_paired_ID = 0;
	item_removed_reason = 0;
	object_ID = 0;
}

std::size_t InputEventBuffer::remaining_event_bytes() {
	const auto start = static_cast<unsigned int>(tell());
	return start <= next_event_pointer ? next_event_pointer - start : 0;
}

std::optional<std::string>
InputEventBuffer::read_display_text(std::size_t max_bytes, std::size_t trailing, bool unicode) {
	const auto remaining = remaining_event_bytes();
	if (remaining <= trailing)
		return std::nullopt;
	const auto *start = address() + tell();
	const auto *end = static_cast<const char *>(std::memchr(start, 0, remaining - trailing));
	if (!end || static_cast<std::size_t>(end - start) > max_bytes)
		return std::nullopt;
	const std::string_view bytes(start, end - start);
	set(tell() + static_cast<int>(bytes.size()) + 1);
	return vangers::network_text::decode(bytes, unicode);
}

void InputEventBuffer::ignore_event() {
	event_ID = 0;
	set(next_event_pointer);
}

OutputEventBuffer::OutputEventBuffer(unsigned int size): XBuffer(size) {
	clear();
}

void OutputEventBuffer::clear() {
	n_event = 0;
	offset = 0;
	pointer_to_the_first_event = 0;
	pointer_to_the_last_event = 0;
	pointer_to_size_of_event = -1;
}

std::optional<std::vector<PlayerSnapshotRow>>
read_player_snapshot(InputEventBuffer &events, bool unicode) {
	if (!events.remaining_event_bytes())
		return std::nullopt;
	const auto count = events.get_byte();
	std::vector<PlayerSnapshotRow> result;
	result.reserve(count);
	for (int i = 0; i < count; ++i) {
		if (events.remaining_event_bytes() < 7 + sizeof(PlayerBody) + 1)
			return std::nullopt;
		PlayerSnapshotRow row;
		events > row.id > row.status > row.world > row.x > row.y;
		auto name = events.read_display_text(
			vangers::network_text::name_limit, sizeof(PlayerBody), unicode
		);
		if (!name)
			return std::nullopt;
		row.name = std::move(*name);
		events.read(&row.body, sizeof(PlayerBody));
		result.push_back(std::move(row));
	}
	if (events.remaining_event_bytes())
		return std::nullopt;
	return result;
}

bool PlayersList::parsing_total_body_query(
	InputEventBuffer &events,
	int global_station_id,
	PlayerData *&my_player,
	bool unicode
) {
	auto rows = read_player_snapshot(events, unicode);
	if (!rows) {
		events.ignore_event();
		return false;
	}
	delete_all();
	my_player = nullptr;
	for (auto &row : *rows) {
		auto *p = new PlayerData(row.id);
		append(p);
		p->status = row.status;
		p->world = row.world;
		p->x = row.x;
		p->y = row.y;
		p->register_chat_name(std::move(row.name));
		if (p->status == FINISHED_STATUS)
			p->chat_identity = 0;
		p->body = row.body;
		if (p->client_ID == global_station_id && (p->status != FINISHED_STATUS || !my_player))
			my_player = p;
	}
	return true;
}

bool process_total_players_response(
	int received_event,
	InputEventBuffer &events,
	PlayersList &players,
	int global_station_id,
	PlayerData *&my_player,
	bool unicode
) {
	if (received_event != TOTAL_LIST_OF_PLAYERS_DATA)
		return false;
	return players.parsing_total_body_query(events, global_station_id, my_player, unicode);
}

void reset_network_session_state(
	int &network_on,
	XSocket &socket,
	OutputEventBuffer &events_out,
	InputEventBuffer &events_in,
	PlayersList &players,
	PlayerData *&my_player
) {
	network_on = 0;
	socket.close();
	events_out.clear();
	events_in.reset();
	players.delete_all();
	my_player = 0;
}
