#ifndef VANGERS_UVS_LIVE_ORDERS_H
#define VANGERS_UVS_LIVE_ORDERS_H

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>

struct uvsVanger;
struct uvsTarget;
struct VangerUnit;

namespace vangers::uvs {

// Issues live movement through the same AI find/order resolves that the game
// itself uses for compass targets. Positions are never written directly: the
// unit navigates to a vector, an enter center or a passage and the normal game
// sensors perform the arrival transition.
//
// Multi-world travel is asynchronous. Travel() and cross-world EnterTown()
// issue the first passage order and Advance() continues the route after each
// live tick and world change. Orders only work for actors with a live
// VangerUnit; actors that are parked in a town or simulated off-screen are
// rejected until they have a unit again.
class LiveOrderController {
  public:
	// Cancels any pending travel and orders the unit to a world position.
	bool Move(uvsVanger *vanger, std::uint32_t actor_id, int x, int y, std::string *error);

	// Enters a town in the current world. A town in another world starts the
	// same multi-world route as Travel() and enters it after arrival.
	bool EnterTown(
		uvsVanger *vanger,
		std::uint32_t actor_id,
		std::string_view town,
		std::string *error
	);

	// Travels to the named world. A world that is already current is accepted
	// as a no-op so scripts can poll it.
	bool Travel(
		uvsVanger *vanger,
		std::uint32_t actor_id,
		std::string_view world,
		std::string *error
	);

	// Instantly moves the player actor into the named escave or spot. A target
	// in another world uses the legacy GO_NEW_WORLD transition: the universe
	// quant changes the world and recreates the live unit from the vanger's
	// mech, then Advance() opens the normal arrival UI. Only the player is
	// allowed; the target must have a loaded shop.
	bool Teleport(
		uvsVanger *vanger,
		std::uint32_t actor_id,
		std::string_view town,
		std::string *error
	);

	// Starts a legacy universe-level route for an off-screen NPC without a
	// live VangerUnit. The normal uvsVanger movement/arrival code drives the
	// route; scripts do not write positions or world pointers.
	bool UniverseEnterTown(
		uvsVanger *vanger,
		std::string_view town,
		std::string *error
	);
	bool UniverseTravel(
		uvsVanger *vanger,
		std::string_view world,
		std::string *error
	);

	// Continues pending routes. Must run on the game thread after the live
	// command apply phase, using the current stable actor id map.
	void Advance(const std::unordered_map<std::uint32_t, uvsVanger *> &actors);

	void Forget(std::uint32_t actor_id);
	void Clear();
	bool HasRequest(std::uint32_t actor_id) const {
		return requests_.find(actor_id) != requests_.end();
	}

  private:
	enum class Kind {
		Move,
		Travel,
		EnterTown,
		Teleport,
	};

	struct Request {
		Kind kind = Kind::Travel;
		int world_index = -1;
		int ordered_world = -1;
		int x = 0;
		int y = 0;
		std::string town;
		uvsVanger *vanger = nullptr;
		uvsTarget *teleport_target = nullptr;
		bool teleport_spot = false;
		bool autopilot_managed = false;
		bool autopilot_before = false;
	};

	bool StartRoute(
		uvsVanger *vanger,
		VangerUnit *unit,
		std::uint32_t actor_id,
		int world_index,
		std::string town,
		std::string *error
	);
	bool AdvanceRoute(uvsVanger *vanger, Request &request);
	bool AdvanceMove(uvsVanger *vanger);
	void ArriveTeleport(uvsVanger *vanger, Request &request);

	void CancelRequest(std::uint32_t actor_id);
	void ActivateAutopilot(VangerUnit *unit, Request &request);
	void RestoreAutopilot(Request &request);

	std::unordered_map<std::uint32_t, Request> requests_;
};

} // namespace vangers::uvs

#endif // VANGERS_UVS_LIVE_ORDERS_H
