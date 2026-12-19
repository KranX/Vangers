#include "../legacy/legacy_state.h"
#include "ui/acs_source_screens.h"

#include "global.h"

#include "actint/aci_scr.h"
#include "actint/acsconst.h"
#include "actint/actint.h"
#include "lang.h"
#include "ui/acs_content.h"
#include "ui/layout_source.h"
#include "xgraph.h"

#include <memory>
#include <string>
#include <utility>

struct actIntDispatcher;

namespace vangers::ui {
namespace {

constexpr const char *kAcsLayouts[] = {
	"pause_game",
	"pause",
	"save",
	"save_scr01",
	"save_scr02",
};

bool Fail(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

} // namespace

bool LoadSourceAcsScreens(std::string *error) {
	auto dispatcher = std::make_unique<aciScreenDispatcher>();
	const bool russian = lang() == RUSSIAN;
	for (const char *layout : kAcsLayouts) {
		script::UiScreenModel model;
		const std::string path = LayoutSourceRoot() + "/ui/layouts/" + layout + ".lua";
		if (!LoadLayoutSource(path, russian, &model, error)) {
			return false;
		}
		aciScreen *screen = nullptr;
		if (!BuildAcsScreen(model, &screen, error)) {
			return false;
		}
		if (screen == nullptr) {
			return Fail(error, std::string("source ACS screen is empty: ") + layout);
		}
		// The native 640x480 in-game pause is centered by the dispatcher,
		// which only shifts screen resources. Shift the source-built objects
		// too so the pre-layout native draw is already centered and does not
		// leave an unshifted copy under the layout frame.
		if (screen->ID == ACS_PAUSE_SCREEN1 && vangers::legacy::act_int_dispatcher() != nullptr &&
			(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) == 0) {
			const int dx = (XGR_MAXX - 640) / 2;
			const int dy = (XGR_MAXY - 480) / 2;
			for (auto *object = static_cast<aciScreenObject *>(screen->objList->fPtr);
				object != nullptr;
				object = static_cast<aciScreenObject *>(object->next)) {
				object->PosX += dx;
				object->PosY += dy;
			}
		}
		dispatcher->AddScreen(screen);
	}
	vangers::legacy::screen_dispatcher() = dispatcher.release();
	return true;
}

} // namespace vangers::ui
