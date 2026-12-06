#ifndef VANGERS_UVS_LIVE_COMMANDS_H
#define VANGERS_UVS_LIVE_COMMANDS_H

#include <string>
#include <string_view>

struct uvsVanger;
struct uvsActInt;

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

// Decodes a prepared ActInt mech type (constructor variants are packed as
// first_constr + (base << 2) + variant) and returns the base car.prm type.
// Returns -1 for an unknown or out-of-range entry.
int PreparedMechType(int actint_type) noexcept;
int PreparedMechVariant(int actint_type) noexcept;
const char *PreparedMechName(int actint_type) noexcept;
uvsActInt *FindPreparedMech(uvsActInt *head, std::string_view name) noexcept;

// Buys/sells one mech at the currently prepared shop. Buying trades the
// current mech back to the shop list without a refund. Selling credits the
// prepared sell price and installs a free raffa replacement.
bool BuyMechFromShop(uvsVanger *vanger, std::string_view mech, std::string *error);
bool SellMechToShop(uvsVanger *vanger, std::string_view mech, std::string *error);

// Buys/sells item instances at the currently prepared shop. These are only
// valid for the player and only while ShopSessionActive() is true.
bool BuyFromShop(uvsVanger *vanger, std::string_view item, int count, std::string *error);
bool SellToShop(uvsVanger *vanger, std::string_view item, int count, std::string *error);

// Adds stock copies of an item that is already in the prepared shop list. The
// list remains the source of truth for prices, params and stock snapshots.
bool RestockShopItem(
	uvsVanger *vanger,
	std::string_view item,
	int count,
	std::string *error
);

// Adds stock copies of a mech already present in the prepared shop list.
bool RestockShopMech(
	uvsVanger *vanger,
	std::string_view mech,
	int count,
	std::string *error
);

// Changes the current bunch stage of the actor's town. The shop screen must be
// closed so its prepared price lists do not become stale.
bool SetTownStage(uvsVanger *vanger, int stage, std::string *error);

// Clamps a script-provided resource value into [0, max]. A negative maximum is
// treated as zero.
inline int ClampResource(int value, int max) noexcept {
	if (max < 0) {
		max = 0;
	}
	if (value < 0) {
		return 0;
	}
	return value > max ? max : value;
}

// Sets the live unit's energy/oxygen resource. Requires an active, connected
// unit and is disabled in network games. The value is clamped to the unit
// maximum, so scripts can poll and set a safe absolute value.
bool SetUnitEnergy(uvsVanger *vanger, int value, std::string *error);
bool SetUnitOxygen(uvsVanger *vanger, int value, std::string *error);

} // namespace vangers::uvs

#endif // VANGERS_UVS_LIVE_COMMANDS_H
