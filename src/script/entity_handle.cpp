#include "entity_handle.h"

#include <algorithm>

namespace vangers::script {

EntityHandle HandleRegistry::Create() {
	EntityHandle handle;
	if (free_indices_.empty()) {
		handle.index = static_cast<std::uint32_t>(slots_.size());
		slots_.emplace_back();
	} else {
		handle.index = free_indices_.back();
		free_indices_.pop_back();
	}

	Slot &slot = slots_[handle.index];
	slot.alive = true;
	handle.generation = slot.generation;
	++alive_count_;
	return handle;
}

bool HandleRegistry::Alive(EntityHandle handle) const noexcept {
	if (!handle.IsValid() || handle.index >= slots_.size()) {
		return false;
	}
	const Slot &slot = slots_[handle.index];
	return slot.alive && slot.generation == handle.generation;
}

bool HandleRegistry::Restore(EntityHandle handle) {
	if (!handle.IsValid()) {
		return false;
	}
	if (handle.index >= slots_.size()) {
		slots_.resize(handle.index + 1);
	}

	Slot &slot = slots_[handle.index];
	if (slot.alive) {
		return false;
	}

	const auto free_position = std::find(free_indices_.begin(), free_indices_.end(), handle.index);
	if (free_position != free_indices_.end()) {
		free_indices_.erase(free_position);
	}

	slot.generation = handle.generation;
	slot.alive = true;
	++alive_count_;
	return true;
}

bool HandleRegistry::Destroy(EntityHandle handle) {
	if (!Alive(handle)) {
		return false;
	}

	Slot &slot = slots_[handle.index];
	slot.alive = false;
	++slot.generation;
	if (slot.generation == 0) {
		slot.generation = 1;
	}

	free_indices_.push_back(handle.index);
	--alive_count_;
	return true;
}

std::size_t HandleRegistry::AliveCount() const noexcept {
	return alive_count_;
}

void HandleRegistry::Clear() {
	slots_.clear();
	free_indices_.clear();
	alive_count_ = 0;
}

} // namespace vangers::script
