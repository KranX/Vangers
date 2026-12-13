#ifndef VANGERS_SCRIPT_COMMAND_BUFFER_H
#define VANGERS_SCRIPT_COMMAND_BUFFER_H

#include <cstddef>
#include <utility>
#include <vector>

namespace vangers::script {

// Per-phase command buffer. Scripts (or the C++ side) append validated
// commands; the game core consumes them after the phase. Main-thread only.
template<typename Command> class CommandBuffer {
  public:
	void Push(const Command &command) {
		commands_.push_back(command);
	}

	void Push(Command &&command) {
		commands_.push_back(std::move(command));
	}

	const std::vector<Command> &Commands() const noexcept {
		return commands_;
	}

	std::vector<Command> Take() {
		std::vector<Command> result = std::move(commands_);
		commands_.clear();
		return result;
	}

	void Reserve(std::size_t capacity) {
		commands_.reserve(capacity);
	}

	void Clear() noexcept {
		commands_.clear();
	}

	bool Empty() const noexcept {
		return commands_.empty();
	}

	std::size_t Size() const noexcept {
		return commands_.size();
	}

  private:
	std::vector<Command> commands_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_COMMAND_BUFFER_H
