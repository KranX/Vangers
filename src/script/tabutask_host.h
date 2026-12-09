#ifndef VANGERS_SCRIPT_TABUTASK_HOST_H
#define VANGERS_SCRIPT_TABUTASK_HOST_H

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

struct lua_State;

namespace vangers::script {

class ScriptEngine;
class GameData;

enum class TabutaskEventType {
	Activate,
	Resolve,
	Erase,
	Cycle,
};

const char *TabutaskEventName(TabutaskEventType type);
bool ParseTabutaskEvent(std::string_view name, TabutaskEventType *type);

// Plain snapshot of one legacy uvsTabuTaskType. It contains no pointers and no
// live game objects; the legacy tabutask driver remains the owner of task state.
struct TabutaskState {
	int id = -1;
	std::string work;	  // canonical name, e.g. base:tabutask/kill
	std::string work_name; // short name, e.g. kill
	int work_id = -1;
	std::string target; // short UI/target name, e.g. vangers
	int target_id = -1;
	int status = 0;
	int cycle = 0;
	int luck = 0;
	int param = 0;
	int world = -1;
	// Item counters; the bridge publishes at most the first four entries.
	std::vector<int> real_counts;
	std::vector<int> required_counts;
};

struct TabutaskEvent {
	TabutaskEventType type = TabutaskEventType::Activate;
	TabutaskState task;
	// Resolve/erase/cycle outcome: 1 good, -1 bad, 0 none.
	int resolution = 0;
};
// Lua notification and completion-condition registry for the legacy tabutask
// driver. Pack scripts register handlers on `vangers.tabutask`; the bridge
// snapshots legacy tasks and dispatches bounded, isolated calls. C++ keeps the
// task lifecycle, reward math and save layout.
class TabutaskHost {
  public:
	explicit TabutaskHost(ScriptEngine &engine, const GameData *data = nullptr);
	~TabutaskHost();

	TabutaskHost(const TabutaskHost &) = delete;
	TabutaskHost &operator=(const TabutaskHost &) = delete;

	// The function is on top of the Lua stack. It is popped on success and
	// failure. `work` is "*" or a canonical base:tabutask/<name>.
	bool Register(
		TabutaskEventType event,
		std::string_view work,
		lua_State *L,
		std::string *error = nullptr
	);

	// Completion condition: fn(task) -> boolean. True marks an active task for
	// the legacy GOOD resolution. `work` follows the same naming rules.
	bool RegisterCondition(
		std::string_view work,
		lua_State *L,
		std::string *error = nullptr
	);

	// Runs every matching notification in registration order. Handler errors
	// are reported but do not stop later handlers.
	bool Notify(const TabutaskEvent &event, std::string *error = nullptr);

	// Evaluates conditions for active tasks in id order. Completed ids are
	// appended to `complete`; duplicate ids are not added. Lua calls are capped
	// per evaluation to bound cost.
	bool EvaluateConditions(
		const std::vector<TabutaskState> &tasks,
		std::vector<int> *complete,
		std::string *error = nullptr
	);

	bool HasHandlers() const noexcept {
		return !notifications_.empty() || !conditions_.empty();
	}
	bool HasCondition(std::string_view work) const;
	std::size_t HandlerCount() const noexcept {
		return notifications_.size();
	}
	std::size_t ConditionCount() const noexcept {
		return conditions_.size();
	}
	std::size_t DroppedConditionCalls() const noexcept {
		return dropped_condition_calls_;
	}

	// Releases every Lua registry reference. Safe to call after the engine has
	// already shut down.
	void Clear();

  private:
	struct Notification {
		TabutaskEventType event = TabutaskEventType::Activate;
		std::string work;
		int ref = -1;
	};

	struct Condition {
		std::string work;
		int ref = -1;
	};

	bool CallHandler(
		int ref,
		const TabutaskState &task,
		const char *resolution,
		bool want_result,
		bool *result,
		std::string *error
	);
	void PushContext(
		lua_State *L,
		const TabutaskState &task,
		const char *resolution
	) const;

	ScriptEngine &engine_;
	const GameData *data_ = nullptr;
	std::vector<Notification> notifications_;
	std::vector<Condition> conditions_;
	std::size_t dropped_condition_calls_ = 0;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_TABUTASK_HOST_H
