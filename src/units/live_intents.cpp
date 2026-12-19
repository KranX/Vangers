#include "../common.h"
#include "../global.h"
#include "lang.h"

#include "../core/effect_names.h"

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

#include "../sound/hmusic.h"
#include "../sound/hsound.h"
#include "effect.h"
#include "live_intents.h"

#include <unordered_map>

bool LiveCreateExplosion(int x, int y, int effect_id, int power, std::string *error) {
	if (effect_id < 0 || effect_id > 255) {
		if (error != nullptr) {
			*error = "effect id must be in 0..255";
		}
		return false;
	}
	vangers::legacy::effect_dispatcher().CreateExplosion(
		Vector(x, y, 0),
		static_cast<unsigned char>(effect_id),
		nullptr,
		power > 0 ? power : (1 << 15),
		0
	);
	return true;
}

namespace {

constexpr bool NamedEffectsMatchEnum() {
	return vangers::core::kNamedEffectCount == 9 &&
		   vangers::core::kNamedEffects[0].legacy_id == EFF_CRUSTER_EXPLOSION &&
		   vangers::core::kNamedEffects[1].legacy_id == EFF_MECHOS_EXPLOSION &&
		   vangers::core::kNamedEffects[2].legacy_id == EFF_MECHOS_COLLISION &&
		   vangers::core::kNamedEffects[3].legacy_id == EFF_SHOT_0 &&
		   vangers::core::kNamedEffects[4].legacy_id == EFF_PICK &&
		   vangers::core::kNamedEffects[5].legacy_id == EFF_DROP &&
		   vangers::core::kNamedEffects[6].legacy_id == EFF_CRASH &&
		   vangers::core::kNamedEffects[7].legacy_id == EFF_THUNDER &&
		   vangers::core::kNamedEffects[8].legacy_id == EFF_CHECKPOINT;
}

static_assert(NamedEffectsMatchEnum(), "named effect table drifted from EFFECT_VALUE");

} // namespace

bool LivePlayEffect(const std::string &name, std::string *error) {
	EFFECT_VALUE effect = EFF_MAX;
	for (const vangers::core::NamedEffect &named : vangers::core::kNamedEffects) {
		if (name == named.name) {
			effect = static_cast<EFFECT_VALUE>(named.legacy_id);
			break;
		}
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

namespace {

std::unordered_map<std::string, void *> g_live_sound_files;
int g_live_sound_channel = 24;

} // namespace

bool LivePlaySoundFile(const std::string &file, std::string *error) {
	if (file.empty()) {
		if (error != nullptr) {
			*error = "live sound file is empty";
		}
		return false;
	}

	void *sample = nullptr;
	const auto found = g_live_sound_files.find(file);
	if (found != g_live_sound_files.end()) {
		sample = found->second;
	} else {
		std::string path = file;
		SoundLoad(path.data(), &sample);
		if (sample == nullptr) {
			if (error != nullptr) {
				*error = "cannot load live sound file: " + file;
			}
			return false;
		}
		g_live_sound_files[file] = sample;
	}

	const int channel = 24 + ((g_live_sound_channel++) & 7);
	SoundStop(channel);
	SoundPlay(sample, channel, 3, 0, 0);
	return true;
}
