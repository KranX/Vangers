#ifndef VANGERS_NETWORK_ENTITY_WORLD_H
#define VANGERS_NETWORK_ENTITY_WORLD_H

namespace vangers::network {

// Mirrors replicated mod entities for the current world into the legacy
// rendered-object list. Revisions replace objects, removals despawn them and a
// world change clears the previous world. Labels are drawn by the scripted
// world object itself.
void NetworkEntityWorldQuant(int world);
void NetworkEntityWorldReset();

} // namespace vangers::network

#endif // VANGERS_NETWORK_ENTITY_WORLD_H
