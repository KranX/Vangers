#include "../global.h"
#include "../common.h"
#include "lang.h"

#include "../3d/3d_math.h"
#include "../3d/3dgraph.h"
#include "../3d/3dobject.h"
#include "../3d/parser.h"

#include "../backg.h"
#include "../common.h"
#include "../sqexp.h"

#include "../particle/df.h"
#include "../particle/light.h"
#include "../particle/particle.h"
#include "../particle/partmap.h"

#include "../sound/hsound.h"
#include "../sound/hmusic.h"
#include "effect.h"
#include "live_intents.h"

bool LiveCreateExplosion(int x, int y, int effect_id, int power, std::string *error) {
	if (effect_id < 0 || effect_id > 255) {
		if (error != nullptr) {
			*error = "effect id must be in 0..255";
		}
		return false;
	}
	EffD.CreateExplosion(
		Vector(x, y, 0),
		static_cast<unsigned char>(effect_id),
		nullptr,
		power > 0 ? power : (1 << 15),
		0
	);
	return true;
}

bool LivePlayEffect(const std::string &name, std::string *error) {
	EFFECT_VALUE effect = EFF_MAX;
	if (name == "explosion_cruster") {
		effect = EFF_CRUSTER_EXPLOSION;
	} else if (name == "explosion") {
		effect = EFF_MECHOS_EXPLOSION;
	} else if (name == "collision") {
		effect = EFF_MECHOS_COLLISION;
	} else if (name == "shot") {
		effect = EFF_SHOT_0;
	} else if (name == "pick") {
		effect = EFF_PICK;
	} else if (name == "drop") {
		effect = EFF_DROP;
	} else if (name == "crash") {
		effect = EFF_CRASH;
	} else if (name == "thunder") {
		effect = EFF_THUNDER;
	} else if (name == "checkpoint") {
		effect = EFF_CHECKPOINT;
	}
	if (effect == EFF_MAX) {
		if (error != nullptr) {
			*error = "unknown live audio request: " + name;
		}
		return false;
	}
	StartEFFECT(effect);
	return true;
}

bool LivePlayMusicFile(const std::string &file, std::string *error) {
	if (file.empty()) {
		if (error != nullptr) {
			*error = "live music file is empty";
		}
		return false;
	}
	xsPlayMusicFile(file.c_str());
	return true;
}
