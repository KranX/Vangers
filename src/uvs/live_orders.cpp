// Keep _ROAD_ and the uvsTarget layout identical to univang.cpp/mechos.cpp.
#include "../global.h"

#include "live_orders.h"

#include "../3d/3d_math.h"
#include "../3d/3dobject.h"

#include "../actint/item_api.h"
#include "../network.h"

#include "live_commands.h"

// uvsapi.h defines the uvsKernel base that mechos.h derives from; the blank
// line keeps clang-format from sorting it back after mechos.h.
#include "units/uvsapi.h"

#include "units/compas.h"
#include "units/hobj.h"
#include "units/mechos.h"
#include "univang.h"

#include <queue>
#include <string>
#include <unordered_set>
#include <utility>

extern int NewWorldX;
extern int NewWorldY;
extern int ChangeArmor;
extern int ChangeEnergy;
extern listElem *EscaveTail;
extern listElem *SpotTail;

uvsPassage *GetPassage(int fromWID, int toWID);

namespace vangers::uvs {
namespace {

struct TownTarget {
	uvsWorld *world = nullptr;
	UnitOrderType enter;
	uvsTarget *target = nullptr;
	int event = UVS_EVENT::GO_ESCAVE;
	int target_type = UVS_TARGET::ESCAVE;
};

// The player's GamerOrderInit() falls back to the first compass entry whenever
// its find list becomes empty. A private vector target is ignored by that
// switch, so a script order does not hand control to a stale compass target
// after it completes. CompasObject::Quant can still draw its marker.
CompasTargetType live_compass_target;

void SetLiveCompassTarget(int x, int y) {
	live_compass_target.ID = CMP_OBJECT_VECTOR;
	live_compass_target.Data = UnitOrderType(x, y, 0);
	live_compass_target.Name = nullptr;
	live_compass_target.aciName = nullptr;
	live_compass_target.Next = nullptr;
	live_compass_target.Prev = nullptr;
	live_compass_target.dFlag = 0;
	vangers::legacy::compas_object().CurrentTarget = &live_compass_target;
}

bool MovementAllowed(const uvsVanger *vanger, std::string *error) {
	if (vangers::legacy::network_on()) {
		if (error != nullptr) {
			*error = "live scripting commands are disabled in network games";
		}
		return false;
	}
	if (vanger == nullptr) {
		if (error != nullptr) {
			*error = "live actor is unavailable";
		}
		return false;
	}
	if (vanger == vangers::legacy::gamer() && ShopSessionActive()) {
		if (error != nullptr) {
			*error = "close the live shop before ordering movement";
		}
		return false;
	}
	return true;
}

VangerUnit *FindLiveUnit(const uvsVanger *vanger) {
	if (vanger == nullptr) {
		return nullptr;
	}
	for (GeneralObject *object = vangers::legacy::action_dispatcher().Tail; object != nullptr; object = object->NextTypeList) {
		if (object->ID != ID_VANGER) {
			continue;
		}
		VangerUnit *unit = static_cast<VangerUnit *>(object);
		if (unit->uvsPoint == vanger && !(unit->Status & SOBJ_DISCONNECT)) {
			return unit;
		}
	}
	return nullptr;
}

bool UnitReady(VangerUnit *unit, std::string *error) {
	if (unit == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no unit (it is in a town or off-screen)";
		}
		return false;
	}
	if (unit->Status & SOBJ_DISCONNECT) {
		if (error != nullptr) {
			*error = "live actor unit is disconnecting";
		}
		return false;
	}
	if (unit->ExternalMode != EXTERNAL_MODE_NORMAL) {
		if (error != nullptr) {
			*error = "live actor is busy entering a town or passage";
		}
		return false;
	}
	return true;
}

uvsWorld *FindWorld(std::string_view name) {
	for (int index = 0; index < WORLD_MAX; ++index) {
		uvsWorld *world = vangers::legacy::world_table()[index];
		if (world != nullptr && world->name != nullptr && name == world->name) {
			return world;
		}
	}
	return nullptr;
}

bool FindTown(std::string_view name, TownTarget *target) {
	if (target == nullptr) {
		return false;
	}
	const std::string key(name);
	if (EscaveTail != nullptr) {
		uvsEscave *escave = static_cast<uvsEscave *>(EscaveTail->seekName(key.c_str()));
		if (escave != nullptr) {
			target->world = escave->Pworld;
			target->enter = escave->unitPtr;
			target->target = static_cast<uvsTarget *>(escave);
			target->event = UVS_EVENT::GO_ESCAVE;
			target->target_type = UVS_TARGET::ESCAVE;
			return target->world != nullptr;
		}
	}
	if (SpotTail != nullptr) {
		uvsSpot *spot = static_cast<uvsSpot *>(SpotTail->seekName(key.c_str()));
		if (spot != nullptr) {
			target->world = spot->Pworld;
			target->enter = spot->unitPtr;
			target->target = static_cast<uvsTarget *>(spot);
			target->event = UVS_EVENT::GO_SPOT;
			target->target_type = UVS_TARGET::SPOT;
			return target->world != nullptr;
		}
	}
	return false;
}

bool Docked(const uvsVanger *vanger) {
	return vanger->status == UVS_VANGER_STATUS::IN_SHOP ||
		   vanger->status == UVS_VANGER_STATUS::SHOPPING ||
		   vanger->status == UVS_VANGER_STATUS::ESCAVE_SLEEPING ||
		   vanger->status == UVS_VANGER_STATUS::SPOT_SLEEPING;
}

bool InTown(const uvsVanger *vanger, std::string_view town) {
	if (!Docked(vanger)) {
		return false;
	}
	if (vanger->Pescave != nullptr && vanger->Pescave->name != nullptr &&
		town == vanger->Pescave->name) {
		return true;
	}
	if (vanger->Pspot != nullptr && vanger->Pspot->name != nullptr && town == vanger->Pspot->name) {
		return true;
	}
	return false;
}

bool UniverseOrderAllowed(const uvsVanger *vanger, std::string *error) {
	if (vanger == nullptr) {
		if (error != nullptr) {
			*error = "live actor is unavailable";
		}
		return false;
	}
	if (vanger == vangers::legacy::gamer()) {
		if (error != nullptr) {
			*error = "universe orders are for off-screen NPCs";
		}
		return false;
	}
	if (FindLiveUnit(vanger) != nullptr) {
		if (error != nullptr) {
			*error = "live actor has a unit; use move/enter_town/travel";
		}
		return false;
	}
	if (vanger->Pworld == nullptr || vanger->Pmechos == nullptr || vanger->orderT == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no world, mech or order list";
		}
		return false;
	}
	if (!Docked(vanger)) {
		if (error != nullptr) {
			*error = "live actor is not sleeping or docked";
		}
		return false;
	}
	return true;
}

bool HasUniverseRoute(uvsWorld *from, uvsWorld *to) {
	if (from == nullptr || to == nullptr) {
		return false;
	}
	if (from == to) {
		return true;
	}
	if (to->gIndex >= MAIN_WORLD_MAX) {
		if (to->pssTmax <= 0 || to->pssT == nullptr || to->pssT[0] == nullptr ||
			to->pssT[0]->Poutput == nullptr) {
			return false;
		}
		to = to->pssT[0]->Poutput;
		if (from == to) {
			return true;
		}
	}

	std::queue<uvsWorld *> pending;
	std::unordered_set<int> visited;
	pending.push(from);
	visited.insert(from->gIndex);
	while (!pending.empty()) {
		uvsWorld *world = pending.front();
		pending.pop();
		for (int i = 0; i < world->pssTmax; ++i) {
			uvsPassage *passage = world->pssT[i];
			if (passage == nullptr || passage->Poutput == nullptr) {
				continue;
			}
			uvsWorld *next = passage->Poutput;
			if (next == to) {
				return true;
			}
			if (visited.insert(next->gIndex).second) {
				pending.push(next);
			}
		}
	}
	return false;
}

int StartUniverseRoute(uvsVanger *vanger, uvsWorld *target, std::string *error) {
	if (!HasUniverseRoute(vanger->Pworld, target)) {
		if (error != nullptr) {
			*error = "no passage route to world: " + std::string(target->name);
		}
		return -1;
	}
	const int offset = vanger->buildWay(vanger->Pworld, target);
	if (offset < 0 || offset >= ORDER_V_MAX) {
		if (error != nullptr) {
			*error = "live route is too long";
		}
		return -1;
	}
	return offset;
}

void SetUniverseOrder(
	uvsVanger *vanger,
	int offset,
	int event,
	int target_type,
	uvsTarget *target
) {
	uvsOrder *order = vanger->orderT + offset;
	order->type = UVS_ORDER::MOVING;
	order->event = event;
	order->target = target_type;
	order->Ptarget = target;
	vanger->status = UVS_VANGER_STATUS::MOVEMENT;
}

void PrepareCompass(VangerUnit *unit, int x, int y) {
	if (unit->Status & SOBJ_ACTIVE) {
		SetLiveCompassTarget(x, y);
	}
}

bool OrderEnter(VangerUnit *unit, const TownTarget &target, std::string *error) {
	if (target.enter.EnterT == nullptr) {
		if (error != nullptr) {
			*error = "town has no live entry point";
		}
		return false;
	}
	unit->aiResolveFind.ClearResolve();
	unit->AddFindResolve(UNIT_ORDER_ENTER, target.enter);
	return true;
}

bool OrderPassage(VangerUnit *unit, uvsPassage *passage, std::string *error) {
	if (passage == nullptr || passage->unitPtr.PassageT == nullptr) {
		if (error != nullptr) {
			*error = "live passage has no unit";
		}
		return false;
	}
	unit->aiResolveFind.ClearResolve();
	unit->AddFindResolve(UNIT_ORDER_PASSAGE, passage->unitPtr);
	return true;
}

bool OrderNextPassage(
	VangerUnit *unit,
	const uvsVanger *vanger,
	int target_world,
	std::string *error
) {
	if (vanger->Pworld == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no world";
		}
		return false;
	}
	uvsPassage *passage = GetPassage(vanger->Pworld->gIndex, target_world);
	if (passage == nullptr) {
		if (error != nullptr) {
			*error = "no live passage route to the target world";
		}
		return false;
	}
	return OrderPassage(unit, passage, error);
}

} // namespace

void LiveOrderController::ActivateAutopilot(VangerUnit *unit, Request &request) {
	if (!(unit->Status & SOBJ_ACTIVE)) {
		return;
	}
	if (!request.autopilot_managed) {
		request.autopilot_managed = true;
		request.autopilot_before = (unit->Status & SOBJ_AUTOMAT) != 0;
	}
	unit->Status |= SOBJ_AUTOMAT;
}

void LiveOrderController::RestoreAutopilot(Request &request) {
	if (!request.autopilot_managed) {
		return;
	}
	if (request.vanger != nullptr) {
		VangerUnit *unit = FindLiveUnit(request.vanger);
		if (unit != nullptr && (unit->Status & SOBJ_ACTIVE)) {
			unit->aiResolveFind.ClearResolve();
			if (vangers::legacy::compas_object().CurrentTarget == &live_compass_target) {
				vangers::legacy::compas_object().CurrentTarget = nullptr;
			}
			if (!request.autopilot_before) {
				unit->Status &= ~SOBJ_AUTOMAT;
			}
		}
	}
	request.autopilot_managed = false;
}

void LiveOrderController::CancelRequest(std::uint32_t actor_id) {
	const auto found = requests_.find(actor_id);
	if (found == requests_.end()) {
		return;
	}
	RestoreAutopilot(found->second);
	requests_.erase(found);
}

bool LiveOrderController::Move(
	uvsVanger *vanger,
	std::uint32_t actor_id,
	int x,
	int y,
	std::string *error
) {
	if (!MovementAllowed(vanger, error)) {
		return false;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (!UnitReady(unit, error)) {
		return false;
	}

	CancelRequest(actor_id);
	Request request;
	request.kind = Kind::Move;
	request.x = x;
	request.y = y;
	request.vanger = vanger;
	ActivateAutopilot(unit, request);
	PrepareCompass(unit, x, y);
	unit->aiResolveFind.ClearResolve();
	unit->AddFindResolve(UNIT_ORDER_VECTOR, UnitOrderType(x, y, 0));
	requests_[actor_id] = std::move(request);
	return true;
}

bool LiveOrderController::EnterTown(
	uvsVanger *vanger,
	std::uint32_t actor_id,
	std::string_view town,
	std::string *error
) {
	if (!MovementAllowed(vanger, error)) {
		return false;
	}
	if (vanger->Pworld == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no world";
		}
		return false;
	}
	if (InTown(vanger, town)) {
		CancelRequest(actor_id);
		return true;
	}

	TownTarget target;
	if (!FindTown(town, &target)) {
		if (error != nullptr) {
			*error = "unknown town: " + std::string(town);
		}
		return false;
	}
	if (target.world == vanger->Pworld) {
		VangerUnit *unit = FindLiveUnit(vanger);
		if (!UnitReady(unit, error)) {
			return false;
		}
		CancelRequest(actor_id);
		Request request;
		request.kind = Kind::EnterTown;
		request.world_index = target.world->gIndex;
		request.ordered_world = target.world->gIndex;
		request.town = std::string(town);
		request.vanger = vanger;
		ActivateAutopilot(unit, request);
		PrepareCompass(unit, vanger->pos_x, vanger->pos_y);
		if (!OrderEnter(unit, target, error)) {
			RestoreAutopilot(request);
			return false;
		}
		requests_[actor_id] = std::move(request);
		return true;
	}

	VangerUnit *unit = FindLiveUnit(vanger);
	if (!UnitReady(unit, error)) {
		return false;
	}
	PrepareCompass(unit, vanger->pos_x, vanger->pos_y);
	return StartRoute(vanger, unit, actor_id, target.world->gIndex, std::string(town), error);
}

bool LiveOrderController::Travel(
	uvsVanger *vanger,
	std::uint32_t actor_id,
	std::string_view world,
	std::string *error
) {
	if (!MovementAllowed(vanger, error)) {
		return false;
	}
	if (vanger->Pworld == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no world";
		}
		return false;
	}
	uvsWorld *target = FindWorld(world);
	if (target == nullptr) {
		if (error != nullptr) {
			*error = "unknown world: " + std::string(world);
		}
		return false;
	}
	if (target == vanger->Pworld) {
		CancelRequest(actor_id);
		return true;
	}

	VangerUnit *unit = FindLiveUnit(vanger);
	if (!UnitReady(unit, error)) {
		return false;
	}
	PrepareCompass(unit, vanger->pos_x, vanger->pos_y);
	return StartRoute(vanger, unit, actor_id, target->gIndex, {}, error);
}

bool LiveOrderController::Teleport(
	uvsVanger *vanger,
	std::uint32_t actor_id,
	std::string_view town,
	std::string *error
) {
	if (!MovementAllowed(vanger, error)) {
		return false;
	}
	if (vanger != vangers::legacy::gamer()) {
		if (error != nullptr) {
			*error = "teleport is only available for the player actor";
		}
		return false;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (!UnitReady(unit, error)) {
		return false;
	}
	TownTarget target;
	if (!FindTown(town, &target) || target.world == nullptr || target.target == nullptr) {
		if (error != nullptr) {
			*error = "unknown live town or spot: " + std::string(town);
		}
		return false;
	}
	const bool spot = target.target_type == UVS_TARGET::SPOT;
	if (spot) {
		const uvsSpot *entry = static_cast<const uvsSpot *>(target.target);
		if (entry->Pshop == nullptr) {
			if (error != nullptr) {
				*error = "target spot has no loaded shop: " + std::string(town);
			}
			return false;
		}
	} else {
		const uvsEscave *entry = static_cast<const uvsEscave *>(target.target);
		if (entry->Pshop == nullptr) {
			if (error != nullptr) {
				*error = "target escave has no loaded shop: " + std::string(town);
			}
			return false;
		}
	}

	CancelRequest(actor_id);
	Request request;
	request.kind = Kind::Teleport;
	request.world_index = target.world->gIndex;
	request.x = target.target->pos_x;
	request.y = target.target->pos_y;
	request.town = std::string(town);
	request.vanger = vanger;
	request.teleport_target = target.target;
	request.teleport_spot = spot;

	if (target.world->gIndex == vangers::legacy::current_world()) {
		vanger->Pworld = target.world;
		vanger->pos_x = request.x;
		vanger->pos_y = request.y;
		ArriveTeleport(vanger, request);
		return true;
	}

	// Cross-world teleport reuses the legacy GO_NEW_WORLD transition. The
	// universe quant calls ChangeWorld() and recreates the live unit from the
	// vanger's mech; Advance() opens the normal arrival UI once the new world
	// is ready. Keep armor/energy across the unit recreation like a passage.
	NewWorldX = request.x;
	NewWorldY = request.y;
	ChangeArmor = unit->Armor;
	ChangeEnergy = unit->Energy;
	unit->Status |= SOBJ_DISCONNECT;
	vanger->Pworld = target.world;
	vanger->pos_x = request.x;
	vanger->pos_y = request.y;
	vanger->Event(UVS_EVENT::GO_NEW_WORLD);
	requests_[actor_id] = std::move(request);
	return true;
}

void LiveOrderController::ArriveTeleport(uvsVanger *vanger, Request &request) {
	if (vanger == nullptr || request.teleport_target == nullptr) {
		return;
	}
	if (request.teleport_spot) {
		vanger->Pescave = nullptr;
		vanger->Pspot = static_cast<uvsSpot *>(request.teleport_target);
		vanger->Event(UVS_EVENT::SPOT_ARRIVAL);
	} else {
		vanger->Pescave = static_cast<uvsEscave *>(request.teleport_target);
		vanger->Pspot = nullptr;
		vanger->Event(UVS_EVENT::ESCAVE_ARRIVAL);
	}
}

bool LiveOrderController::UniverseEnterTown(
	uvsVanger *vanger,
	std::string_view town,
	std::string *error
) {
	if (!MovementAllowed(vanger, error) || !UniverseOrderAllowed(vanger, error)) {
		return false;
	}
	TownTarget target;
	if (!FindTown(town, &target)) {
		if (error != nullptr) {
			*error = "unknown town: " + std::string(town);
		}
		return false;
	}
	if (InTown(vanger, town)) {
		return true;
	}

	int offset = 0;
	if (vanger->Pworld != target.world) {
		offset = StartUniverseRoute(vanger, target.world, error);
		if (offset < 0) {
			return false;
		}
	}
	SetUniverseOrder(vanger, offset, target.event, target.target_type, target.target);
	return true;
}

bool LiveOrderController::UniverseTravel(
	uvsVanger *vanger,
	std::string_view world,
	std::string *error
) {
	if (!MovementAllowed(vanger, error) || !UniverseOrderAllowed(vanger, error)) {
		return false;
	}
	uvsWorld *target = FindWorld(world);
	if (target == nullptr) {
		if (error != nullptr) {
			*error = "unknown world: " + std::string(world);
		}
		return false;
	}
	if (target == vanger->Pworld) {
		return true;
	}
	if (target->escTmax <= 0 || target->escT == nullptr || target->escT[0] == nullptr) {
		if (error != nullptr) {
			*error = "target world has no escave: " + std::string(world);
		}
		return false;
	}

	const int offset = StartUniverseRoute(vanger, target, error);
	if (offset < 0) {
		return false;
	}
	SetUniverseOrder(
		vanger,
		offset,
		UVS_EVENT::GO_ESCAVE,
		UVS_TARGET::ESCAVE,
		static_cast<uvsTarget *>(target->escT[0])
	);
	return true;
}

bool LiveOrderController::StartRoute(
	uvsVanger *vanger,
	VangerUnit *unit,
	std::uint32_t actor_id,
	int world_index,
	std::string town,
	std::string *error
) {
	CancelRequest(actor_id);
	Request request;
	request.kind = town.empty() ? Kind::Travel : Kind::EnterTown;
	request.world_index = world_index;
	request.ordered_world = vanger->Pworld->gIndex;
	request.town = std::move(town);
	request.vanger = vanger;
	ActivateAutopilot(unit, request);
	if (!OrderNextPassage(unit, vanger, world_index, error)) {
		RestoreAutopilot(request);
		return false;
	}
	requests_[actor_id] = std::move(request);
	return true;
}

bool LiveOrderController::AdvanceRoute(uvsVanger *vanger, Request &request) {
	if (vanger->Pworld == nullptr) {
		return false;
	}
	const int current = vanger->Pworld->gIndex;

	if (current == request.world_index) {
		if (request.town.empty()) {
			return false; // route complete
		}
		VangerUnit *unit = FindLiveUnit(vanger);
		if (unit == nullptr || !UnitReady(unit, nullptr)) {
			return true; // wait for the world/docking transition to finish
		}
		if (request.ordered_world == current && unit->aiResolveFind.Num != 0) {
			return true; // entry order is already active
		}
		TownTarget target;
		if (!FindTown(request.town, &target) || target.world != vanger->Pworld) {
			return false;
		}
		PrepareCompass(unit, vanger->pos_x, vanger->pos_y);
		if (!OrderEnter(unit, target, nullptr)) {
			return false;
		}
		request.ordered_world = current;
		return true; // wait for the docking transition
	}

	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr || !UnitReady(unit, nullptr)) {
		return true;
	}
	if (request.ordered_world == current && unit->aiResolveFind.Num != 0) {
		return true; // passage order is already active
	}
	PrepareCompass(unit, vanger->pos_x, vanger->pos_y);
	if (!OrderNextPassage(unit, vanger, request.world_index, nullptr)) {
		return false;
	}
	request.ordered_world = current;
	return true;
}

bool LiveOrderController::AdvanceMove(uvsVanger *vanger) {
	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr || !(unit->Status & SOBJ_AUTOMAT)) {
		return false;
	}
	return unit->aiResolveFind.Num != 0;
}

void LiveOrderController::Advance(const std::unordered_map<std::uint32_t, uvsVanger *> &actors) {
	if (vangers::legacy::network_on()) {
		for (auto &entry : requests_) {
			RestoreAutopilot(entry.second);
		}
		requests_.clear();
		return;
	}

	for (auto it = requests_.begin(); it != requests_.end();) {
		const auto found = actors.find(it->first);
		if (found == actors.end() || found->second == nullptr) {
			it = requests_.erase(it);
			continue;
		}
		uvsVanger *vanger = found->second;
		Request &request = it->second;
		request.vanger = vanger;

		if (request.kind == Kind::Move) {
			if (!AdvanceMove(vanger)) {
				RestoreAutopilot(request);
				it = requests_.erase(it);
				continue;
			}
			++it;
			continue;
		}

		if (request.kind == Kind::Teleport) {
			if (vanger->Pworld == nullptr || vanger->Pworld->gIndex != request.world_index) {
				it = requests_.erase(it);
				continue;
			}
			if (vanger->status == UVS_VANGER_STATUS::GO_NEW_WORLD) {
				++it;
				continue;
			}
			ArriveTeleport(vanger, request);
			it = requests_.erase(it);
			continue;
		}

		VangerUnit *unit = FindLiveUnit(vanger);
		if (unit != nullptr && (unit->Status & SOBJ_ACTIVE) &&
			(!(unit->Status & SOBJ_AUTOMAT) || vangers::legacy::compas_object().CurrentTarget != &live_compass_target)) {
			// The player cancelled autopilot or chose a different compass target.
			RestoreAutopilot(request);
			it = requests_.erase(it);
			continue;
		}
		if (!request.town.empty() && InTown(vanger, request.town)) {
			RestoreAutopilot(request);
			it = requests_.erase(it);
			continue;
		}
		if (!AdvanceRoute(vanger, request)) {
			RestoreAutopilot(request);
			it = requests_.erase(it);
			continue;
		}
		++it;
	}
}

void LiveOrderController::Clear() {
	for (auto &entry : requests_) {
		RestoreAutopilot(entry.second);
	}
	requests_.clear();
}

void LiveOrderController::Forget(std::uint32_t actor_id) {
	CancelRequest(actor_id);
}

} // namespace vangers::uvs
