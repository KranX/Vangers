#include "inventory.h"

#include <utility>

namespace vangers::core {
namespace {

bool Fail(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

} // namespace

int Inventory::Count(std::string_view item) const {
	const auto found = items_.find(std::string(item));
	return found == items_.end() ? 0 : found->second;
}

bool Inventory::Add(std::string_view item, int count, std::string *error) {
	if (item.empty()) {
		return Fail(error, "inventory item name is empty");
	}
	if (count <= 0) {
		return Fail(error, "inventory count must be positive");
	}
	items_[std::string(item)] += count;
	return true;
}

bool Inventory::Remove(std::string_view item, int count, std::string *error) {
	if (item.empty()) {
		return Fail(error, "inventory item name is empty");
	}
	if (count <= 0) {
		return Fail(error, "inventory count must be positive");
	}

	const auto found = items_.find(std::string(item));
	if (found == items_.end() || found->second < count) {
		return Fail(error, "not enough items");
	}

	found->second -= count;
	if (found->second == 0) {
		items_.erase(found);
	}
	return true;
}

void Inventory::Clear() {
	items_.clear();
}

} // namespace vangers::core
