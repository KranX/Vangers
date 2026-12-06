// Keep _ROAD_ and the uvsTarget layout identical to univang.cpp/mechos.cpp.
#include "../global.h"

#include "live_orders.h"

#include "../3d/3d_math.h"
#include "../3d/3dobject.h"

#include "../actint/item_api.h"
#include "../network.h"

#include "live_commands.h"
#include "units/uvsapi.h"
#include "units/compas.h"
#include "units/hobj.h"
#include "units/mechos.h"
#include "univang.h"

#include <string>
#include <utility>

extern uvsVanger *Gamer;
extern int NetworkON;
extern listElem *EscaveTail;
extern listElem *SpotTail;

uvsPassage *GetPassage(int fromWID, int toWID);

namespace vangers::uvs {
namespace {

struct TownTarget {
	uvsWorld *world = nullptr;
	UnitOrderType enter;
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
	CompasObj.CurrentTarget = &live_compass_target;
}

bool MovementAllowed(const uvsVanger *vanger, std::string *error) {
	if (NetworkON) {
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
	if (vanger == Gamer && ShopSessionActive()) {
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
	for (GeneralObject *object = ActD.Tail; object != nullptr; object = object->NextTypeList) {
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
		uvsWorld *world = WorldTable[index];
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
			return target->world != nullptr;
		}
	}
	if (SpotTail != nullptr) {
		uvsSpot *spot = static_cast<uvsSpot *>(SpotTail->seekName(key.c_str()));
		if (spot != nullptr) {
			target->world = spot->Pworld;
			target->enter = spot->unitPtr;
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
			if (CompasObj.CurrentTarget == &live_compass_target) {
				CompasObj.CurrentTarget = nullptr;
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
	return StartRoute(
		vanger,
		unit,
		actor_id,
		target.world->gIndex,
		std::string(town),
		error
	);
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
	if (NetworkON) {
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

		VangerUnit *unit = FindLiveUnit(vanger);
		if (unit != nullptr && (unit->Status & SOBJ_ACTIVE) &&
			(!(unit->Status & SOBJ_AUTOMAT) || CompasObj.CurrentTarget != &live_compass_target)) {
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
