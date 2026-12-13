#ifndef VANGERS_UVS_LIVE_INVENTORY_H
#define VANGERS_UVS_LIVE_INVENTORY_H

namespace vangers::uvs {

// Legacy uvsMechos box rule: items occupy slots 0..3, and unused capacity of a
// smaller slot can spill into the next one. This function mirrors the check in
// uvsVanger::addItem without touching live state, so a command can be rejected
// atomically before any item is linked.
bool FitsItemBox(const int box[4], const int used[4], int item_size, int count) noexcept;

} // namespace vangers::uvs

#endif // VANGERS_UVS_LIVE_INVENTORY_H
