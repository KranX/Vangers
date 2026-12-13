#ifndef VANGERS_SCRIPT_ENTITY_HANDLE_H
#define VANGERS_SCRIPT_ENTITY_HANDLE_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace vangers::script {

// Stable, generation-checked reference to a game object. Scripts never see
// raw pointers or container indices; a destroyed/reused slot invalidates old
// handles automatically.
struct EntityHandle {
	static constexpr std::uint32_t INVALID_INDEX = 0xFFFFFFFFu;

	std::uint32_t index = INVALID_INDEX;
	std::uint32_t generation = 0;

	bool IsValid() const noexcept {
		return index != INVALID_INDEX && generation != 0;
	}

	friend bool operator==(EntityHandle left, EntityHandle right) noexcept {
		return left.index == right.index && left.generation == right.generation;
	}

	friend bool operator!=(EntityHandle left, EntityHandle right) noexcept {
		return !(left == right);
	}
};

class HandleRegistry {
  public:
	EntityHandle Create();
	bool Restore(EntityHandle handle);
	bool Alive(EntityHandle handle) const noexcept;
	bool Destroy(EntityHandle handle);
	std::size_t AliveCount() const noexcept;
	void Clear();

  private:
	struct Slot {
		std::uint32_t generation = 1;
		bool alive = false;
	};

	std::vector<Slot> slots_;
	std::vector<std::uint32_t> free_indices_;
	std::size_t alive_count_ = 0;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_ENTITY_HANDLE_H
