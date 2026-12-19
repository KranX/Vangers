#include "../global.h"
#include "lang.h"

#include "../zmod_client.h"
#include "../runtime.h"

#include "../3d/3d_math.h"
#include "../3d/3dgraph.h"
#include "../3d/3dobject.h"
#include "../3d/parser.h"

#include "../backg.h"
#include "../common.h"
#include "../sqexp.h"

#include "../terra/render.h"
#include "../terra/vmap.h"
#include "../terra/world.h"

#include "../iscreen/controls.h"
#include "../iscreen/iscreen_options.h"

#include "../actint/item_api.h"
#include "../core/ai_profile.h"
#include "../core/item_rules.h"
#include "../core/mech_trade.h"
#include "../core/sensor_rules.h"
#include "../core/universe.h"
#include "../core/vanger_rules.h"
#include "../network.h"
#include "../xgamepad.h"
#include "../units/scripted_world_object.h"
#include "../units/uvsapi.h"

#include "../uvs/live_content.h"
#include "../uvs/univang.h"

#include "../dast/poly3d.h"

#include "../particle/df.h"
#include "../particle/light.h"
#include "../particle/particle.h"
#include "../particle/partmap.h"

#include "../sound/hsound.h"
#include "../units/compas.h"
#include "../units/effect.h"
#include "../units/hobj.h"
#include "../units/items.h"
#include "../units/mechos.h"
#include "../units/moveland.h"
#include "../units/sensor.h"
#include "../units/track.h"

#include "legacy_state.h"

namespace vangers::legacy {

GameObjectDispatcher &game_dispatcher() {
	static GameObjectDispatcher dispatcher;
	return dispatcher;
}

ModelDispatcher &model_dispatcher() {
	static ModelDispatcher dispatcher;
	return dispatcher;
}

ActionDispatcher &action_dispatcher() {
	static ActionDispatcher dispatcher;
	return dispatcher;
}

EffectDispatcher &effect_dispatcher() {
	static EffectDispatcher dispatcher;
	return dispatcher;
}

InsectList &insect_dispatcher() {
	static InsectList dispatcher;
	return dispatcher;
}

PalConstructor &pal_constructor() {
	static PalConstructor dispatcher;
	return dispatcher;
}

CompasObject &compas_object() {
	static CompasObject object;
	return object;
}

} // namespace vangers::legacy
