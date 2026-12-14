#include "script/live_network.h"
#include "script/live_session.h"
#include "script/script_engine.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

class RecordingNetworkSink final: public vangers::script::LiveNetworkSink {
  public:
	std::vector<vangers::script::LiveNetworkObject> Objects() override {
		return entities;
	}

	bool SubmitCreate(
		const vangers::script::LiveNetworkCreateRequest &request,
		std::string *error
	) override {
		(void)error;
		creates.push_back(request);
		return !reject;
	}

	bool SubmitUpdate(
		const vangers::script::LiveNetworkUpdateRequest &request,
		std::string *error
	) override {
		(void)error;
		updates.push_back(request);
		return !reject;
	}

	bool SubmitDelete(std::uint64_t id, std::string *error) override {
		(void)error;
		deletes.push_back(id);
		return !reject;
	}

	bool SubmitAction(
		const vangers::script::LiveNetworkAction &action,
		std::string *error
	) override {
		actions.push_back(action);
		if (reject_actions) {
			if (error != nullptr) {
				*error = "action rejected by test sink";
			}
			return false;
		}
		return true;
	}

	std::vector<vangers::script::LiveNetworkObject> entities;
	std::vector<vangers::script::LiveNetworkCreateRequest> creates;
	std::vector<vangers::script::LiveNetworkUpdateRequest> updates;
	std::vector<std::uint64_t> deletes;
	std::vector<vangers::script::LiveNetworkAction> actions;
	bool reject = false;
	bool reject_actions = false;
};

bool NumberIs(
	vangers::script::ScriptEngine &engine,
	const char *expression,
	double expected,
	const std::string &name
) {
	std::string error;
	double value = 0;
	if (!engine.EvaluateNumber(expression, &value, &error)) {
		Check(false, name, error);
		return false;
	}
	return value == expected;
}

} // namespace

int main() {
	using namespace vangers::script;

	LiveScriptSession session(TEST_SCRIPTS_DIR);
	std::string error;
	Check(session.Initialize(&error), "initialize live session", error);
	if (!session.IsInitialized()) {
		return 1;
	}

	RecordingNetworkSink sink;
	LiveNetworkObject entity;
	entity.id = 42;
	entity.object_type = "example:snake_checkpoint";
	entity.type_version = 2;
	entity.owner = 2;
	entity.world = 3;
	entity.x = 10;
	entity.y = 20;
	entity.radius = 16;
	entity.revision = 4;
	entity.properties.push_back({"slot", LiveNetworkPropertyType::Text, 0, "checkpoint"});
	entity.properties.push_back({"checkpoint_index", LiveNetworkPropertyType::Int, 7, {}});
	sink.entities.push_back(entity);
	session.SetNetworkSink(&sink);

	Check(
		session.Engine().LoadString(
			"assert(#vangers.net.entities() == 1)\n"
			"assert(#vangers.net.entities({ object_type = 'example:snake_checkpoint', "
			"world = 3, properties = { slot = 'checkpoint' } }) == 1)\n"
			"assert(#vangers.net.entities({ slot = 'progress' }) == 0)\n"
			"assert(#vangers.net.entities({ limit = 0 }) == 0)\n"
			"local one = vangers.net.get(42)\n"
			"assert(one and one.id == 42 and one.object_type == 'example:snake_checkpoint')\n"
			"assert(one.properties.slot == 'checkpoint' and one.properties.checkpoint_index == 7)\n"
			"assert(vangers.net.get(999) == nil)\n",
			"net read",
			&error
		),
		"read api",
		error
	);
	Check(
		session.Engine().LoadString(
			"assert(type(vangers.net.objects.create) == 'function')\n"
			"assert(type(vangers.net.objects.update) == 'function')\n"
			"assert(type(vangers.net.objects.delete) == 'function')\n"
			"assert(type(vangers.net.actions.chat) == 'function')\n"
			"assert(vangers.net.actions.chat('hello'))\n"
			"assert(vangers.net.actions.team(3))\n"
			"assert(vangers.net.actions.request('ping', 'pong'))\n"
			"local pending = vangers.net.actions.pending()\n"
			"assert(#pending == 3)\n"
			"assert(pending[1].action == 'chat' and pending[1].payload == 'hello')\n"
			"assert(pending[3].action == 'ping' and pending[3].payload == 'pong')\n",
			"net objects and actions",
			&error
		),
		"net objects/actions aliases",
		error
	);

	Check(
		session.Engine().LoadString(
			"created = 0\n"
			"updated = 0\n"
			"removed = 0\n"
			"vangers.events.on('entity_created', function(e) created = created + e.id end)\n"
			"vangers.events.on('entity_updated', function(e) updated = updated + e.revision end)\n"
			"vangers.events.on('entity_removed', function(e) removed = removed + e.id end)\n",
			"net hooks",
			&error
		),
		"hook registration",
		error
	);

	LiveNetworkObject created = entity;
	created.id = 7;
	session.QueueNetworkEvent(LiveNetworkEventKind::Created, created);
	LiveNetworkObject updated = entity;
	updated.revision = 9;
	session.QueueNetworkEvent(LiveNetworkEventKind::Updated, updated);
	LiveNetworkObject removed = entity;
	removed.id = 5;
	session.QueueNetworkEvent(LiveNetworkEventKind::Removed, removed);

	Check(session.Tick(1, &error), "tick hooks", error);
	Check(NumberIs(session.Engine(), "created", 7, "created hook"), "created hook value");
	Check(NumberIs(session.Engine(), "updated", 9, "updated hook"), "updated hook value");
	Check(NumberIs(session.Engine(), "removed", 5, "removed hook"), "removed hook value");

	Check(
		session.Engine().LoadString(
			"ok_create = vangers.net.objects.create({ object_type = 'example:snake_checkpoint', "
			"world = 3, x = 1, y = 2, properties = { slot = 'checkpoint', "
			"checkpoint_index = 1 } })\n"
			"ok_update = vangers.net.objects.update({ id = 42, properties = { expected = 1 } })\n"
			"ok_delete = vangers.net.objects.delete(42)\n",
			"net intents",
			&error
		),
		"queue intents",
		error
	);
	Check(session.Tick(2, &error), "tick intents", error);
	Check(sink.creates.size() == 1, "one create queued");
	Check(
		sink.creates.size() == 1 && sink.creates[0].object_type == "example:snake_checkpoint" &&
			sink.creates[0].properties.size() == 2,
		"create request payload"
	);
	Check(sink.updates.size() == 1 && sink.updates[0].id == 42, "one update queued");
	Check(
		sink.updates.size() == 1 && sink.updates[0].properties.size() == 1 &&
			sink.updates[0].properties[0].name == "expected" &&
			sink.updates[0].properties[0].int_value == 1,
		"update request payload"
	);
	Check(sink.deletes.size() == 1 && sink.deletes[0] == 42, "one delete queued");
	Check(sink.actions.size() == 3, "three actions drained");
	Check(
		sink.actions.size() == 3 && sink.actions[0].action == "chat" &&
			sink.actions[0].payload == "hello" && sink.actions[1].action == "team" &&
			sink.actions[1].payload == "3" && sink.actions[2].action == "ping" &&
			sink.actions[2].payload == "pong",
		"action payloads"
	);
	Check(
		NumberIs(session.Engine(), "#vangers.net.actions.pending()", 0, "pending cleared"),
		"actions leave the pending queue after tick"
	);
	Check(
		session.NetworkIntentsApplied() == 6,
		"create, update, delete and three actions were applied",
		std::to_string(session.NetworkIntentsApplied())
	);

	sink.reject_actions = true;
	Check(
		session.Engine().LoadString(
			"assert(vangers.net.actions.chat('again'))\n", "queue rejected action", &error
		),
		"queue rejected action",
		error
	);
	Check(session.Tick(3, &error), "tick rejected action", error);
	Check(
		session.LastNetworkError().find("action rejected") != std::string::npos,
		"action rejection is reported",
		session.LastNetworkError()
	);
	Check(
		NumberIs(session.Engine(), "#vangers.net.actions.pending()", 0, "pending after reject"),
		"rejected action still leaves the queue"
	);

	session.SetNetworkSink(nullptr);
	Check(
		session.Engine().LoadString(
			"assert(#vangers.net.entities() == 0)\n"
			"local ok, err = vangers.net.objects.create({ object_type = 'example:snake_checkpoint' })\n"
			"assert(ok == false and type(err) == 'string')\n",
			"net unavailable",
			&error
		),
		"network unavailable",
		error
	);

	return failures == 0 ? 0 : 1;
}
