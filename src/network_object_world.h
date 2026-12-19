#ifndef VANGERS_NETWORK_OBJECT_WORLD_H
#define VANGERS_NETWORK_OBJECT_WORLD_H

namespace vangers::network {

class NetworkObjectStore;

// Mirrors replicated mod objects for the current world into the legacy
// rendered-object list. Revisions replace objects, removals despawn them and a
// world change clears the previous world. Labels are drawn by the Lua world
// object itself.
void NetworkObjectWorldQuant(int world, const NetworkObjectStore &objects);
void NetworkObjectWorldReset();

} // namespace vangers::network

#endif // VANGERS_NETWORK_OBJECT_WORLD_H
