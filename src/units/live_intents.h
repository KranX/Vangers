#ifndef VANGERS_UNITS_LIVE_INTENTS_H
#define VANGERS_UNITS_LIVE_INTENTS_H

#include <string>

// Game-side adapters for transient live script intents. They live in a normal
// units translation unit because effect.h depends on the legacy particle/base
// include order used by the game objects.
bool LiveCreateExplosion(int x, int y, int effect_id, int power, std::string *error);
bool LivePlayEffect(const std::string &name, std::string *error);
bool LivePlayMusicFile(const std::string &file, std::string *error);

#endif // VANGERS_UNITS_LIVE_INTENTS_H
