#ifndef VANGERS_CORE_SHOP_RULES_H
#define VANGERS_CORE_SHOP_RULES_H

namespace vangers::core {

// Poponka is a special bottle set: all bottles except the one reserved by the
// current world/dolly id are stocked. A non-positive maximum means no bottles.
int PoponkaQuantity(int poponka_max);

// Advances the bottle index used while filling the shop, skipping the reserved
// `skip` id and wrapping at `poponka_max`.
int NextPoponkaIndex(int index, int skip, int poponka_max);

} // namespace vangers::core

#endif // VANGERS_CORE_SHOP_RULES_H
