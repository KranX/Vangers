#include "script/command_buffer.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name << '\n';
}

struct TestCommand {
	int type = 0;
	int value = 0;
};

} // namespace

int main() {
	using namespace vangers::script;

	CommandBuffer<TestCommand> buffer;
	Check(buffer.Empty(), "buffer starts empty");
	Check(buffer.Size() == 0, "buffer starts at size zero");

	TestCommand first;
	first.type = 1;
	first.value = 10;
	buffer.Push(first);

	buffer.Push(TestCommand{2, 20});
	Check(!buffer.Empty(), "buffer is not empty");
	Check(buffer.Size() == 2, "buffer size");
	Check(buffer.Commands()[0].type == 1, "first command order");
	Check(buffer.Commands()[1].value == 20, "second command value");

	const std::vector<TestCommand> taken = buffer.Take();
	Check(taken.size() == 2, "take returns all commands");
	Check(taken[0].value == 10, "take preserves order");
	Check(buffer.Empty(), "take clears the buffer");

	buffer.Reserve(8);
	buffer.Push(TestCommand{3, 30});
	buffer.Clear();
	Check(buffer.Empty(), "clear removes commands");

	return failures == 0 ? 0 : 1;
}
