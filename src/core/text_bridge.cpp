#include "text_bridge.h"

namespace vangers::core {
namespace {

const TextBridge *g_bridge = nullptr;

} // namespace

void SetTextBridge(const TextBridge *bridge) {
	g_bridge = bridge;
}

const TextBridge *CurrentTextBridge() {
	return g_bridge;
}

} // namespace vangers::core
