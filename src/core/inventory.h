#ifndef VANGERS_CORE_INVENTORY_H
#define VANGERS_CORE_INVENTORY_H

#include <map>
#include <string>
#include <string_view>

namespace vangers::core {

// Named item counts shared by the renderer-free shop and headless core. The
// real uvsVanger inventory is a list of item instances; this class is the
// migration seam for the parts that only need stable names and quantities.
class Inventory {
  public:
	int Count(std::string_view item) const;
	bool Add(std::string_view item, int count, std::string *error = nullptr);
	bool Remove(std::string_view item, int count, std::string *error = nullptr);
	void Clear();

	const std::map<std::string, int> &Items() const noexcept {
		return items_;
	}
	bool Empty() const noexcept {
		return items_.empty();
	}

  private:
	std::map<std::string, int> items_;
};

} // namespace vangers::core

#endif // VANGERS_CORE_INVENTORY_H
