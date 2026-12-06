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

// True while the legacy shop screen has prepared the player's ActInt inventory
// lists. Trade commands only operate on those already-priced lists.
bool ShopSessionActive() noexcept;

// Current player mech type while the shop lists are prepared, or -1.
int PlayerMechType() noexcept;

// Buys/sells item instances at the currently prepared shop. These are only
// valid for the player and only while ShopSessionActive() is true.
bool BuyFromShop(uvsVanger *vanger, std::string_view item, int count, std::string *error);
bool SellToShop(uvsVanger *vanger, std::string_view item, int count, std::string *error);

// Changes the current bunch stage of the actor's town. The shop screen must be
// closed so its prepared price lists do not become stale.
bool SetTownStage(uvsVanger *vanger, int stage, std::string *error);

} // namespace vangers::uvs

#endif // VANGERS_UVS_LIVE_COMMANDS_H
