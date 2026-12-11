#include "ui/actint_source_mode.h"

namespace vangers::ui {
namespace {

bool g_source_only_mode = false;

} // namespace

void SetActIntSourceOnlyMode(bool enabled) {
	g_source_only_mode = enabled;
}

bool ActIntSourceOnlyMode() {
	return g_source_only_mode;
}

} // namespace vangers::ui
