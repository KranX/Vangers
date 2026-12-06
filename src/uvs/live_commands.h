#ifndef VANGERS_UVS_LIVE_COMMANDS_H
#define VANGERS_UVS_LIVE_COMMANDS_H

#include <string>
#include <string_view>

struct uvsVanger;

namespace vangers::uvs {

// Resolves a legacy item.prm name to its uvsItem type. Returns -1 when the
// table is not loaded or the name is unknown.
int FindItemType(std::string_view name) noexcept;

// Validates the request against the live mech box and then links new item
// instances. The whole command is rejected before mutation when it cannot fit.
bool AddItems(uvsVanger *vanger, std::string_view item, int count, std::string *error);

// Removes item instances of the named type from the live inventory. The whole
// command is rejected when the actor does not own enough instances.
bool RemoveItems(uvsVanger *vanger, std::string_view item, int count, std::string *error);

} // namespace vangers::uvs

#endif // VANGERS_UVS_LIVE_COMMANDS_H
