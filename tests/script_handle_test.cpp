#include "script/entity_handle.h"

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

} // namespace

int main() {
	using namespace vangers::script;

	HandleRegistry registry;
	Check(registry.AliveCount() == 0, "registry starts empty");

	const EntityHandle first = registry.Create();
	Check(first.IsValid(), "first handle is valid");
	Check(registry.Alive(first), "first handle is alive");
	Check(registry.AliveCount() == 1, "one live handle");

	const EntityHandle second = registry.Create();
	Check(second.IsValid(), "second handle is valid");
	Check(second.index != first.index, "handles use different slots");
	Check(registry.AliveCount() == 2, "two live handles");

	Check(!registry.Destroy(EntityHandle{}), "invalid handle cannot be destroyed");
	Check(!registry.Destroy(EntityHandle{999, 1}), "out-of-range handle is stale");
	Check(registry.AliveCount() == 2, "failed destroys do not change the count");

	Check(registry.Destroy(first), "first handle can be destroyed");
	Check(!registry.Alive(first), "destroyed handle is stale");
	Check(registry.AliveCount() == 1, "one handle remains");

	const EntityHandle reused = registry.Create();
	Check(reused.index == first.index, "freed slot is reused");
	Check(reused.generation != first.generation, "reused slot has a new generation");
	Check(!registry.Alive(first), "old handle does not alias the reused slot");
	Check(registry.Alive(reused), "new handle is alive");
	Check(registry.AliveCount() == 2, "reused slot increases the count");

	Check(!registry.Destroy(first), "stale handle cannot be destroyed twice");
	Check(registry.Destroy(second), "second handle can be destroyed");
	Check(registry.Destroy(reused), "reused handle can be destroyed");
	Check(registry.AliveCount() == 0, "all handles destroyed");

	const EntityHandle after_clear = registry.Create();
	Check(registry.Alive(after_clear), "create after destroy");
	registry.Clear();
	Check(registry.AliveCount() == 0, "clear removes all handles");
	Check(!registry.Alive(after_clear), "clear invalidates handles");

	Check(registry.Restore(after_clear), "restore handle");
	Check(registry.Alive(after_clear), "restored handle is alive");
	Check(registry.AliveCount() == 1, "restore updates the count");
	Check(!registry.Restore(after_clear), "restore rejects a live handle");
	Check(registry.Restore(EntityHandle{5, 99}), "restore creates a slot");
	Check(registry.Alive(EntityHandle{5, 99}), "restored slot is alive");
	Check(registry.AliveCount() == 2, "restored slot count");

	return failures == 0 ? 0 : 1;
}
