#ifndef VANGERS_CORE_UNIVERSE_H
#define VANGERS_CORE_UNIVERSE_H

#include "inventory.h"
#include "shop.h"
#include "world_types.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::core {

struct UniverseWorld {
	std::string name;
	int x_power = 0;
	int y_power = 0;
};

struct UniverseTown {
	std::string name;
	std::string world;
	TownKind kind = TownKind::Spot;
	int x = 0;
	int y = 0;
};

struct UniversePassage {
	std::string from_world;
	std::string to_world;
	int x = 0;
	int y = 0;
};

// A queued off-screen order. Move applies immediately on the next advance;
// EnterTown/Travel consume one passage leg per AdvanceOrders call. `route`
// holds the remaining worlds after the actor's current world.
enum class UniverseOrderType {
	Move,
	EnterTown,
	Travel,
};

struct UniverseOrder {
	UniverseOrderType type = UniverseOrderType::Move;
	std::uint32_t actor_id = 0;
	int x = 0;
	int y = 0;
	std::string target;
	std::vector<std::string> route;
};

// One live inventory entry. The renderer-free core normally only needs item
// counts, but the legacy uvs inventory keeps per-instance params (durability,
// ammunition and similar); live snapshots expose them without changing the
// deterministic counts used by shop and save state.
struct ItemInstance {
	std::string name;
	int param1 = 0;
	int param2 = 0;
};

// Renderer-free actor state. The live uvsVanger keeps the same core fields
// alongside pointers, units and network state; this struct is the migration
// seam for gameplay logic that only needs the data below.
struct ActorState {
	std::uint32_t id = 0;
	std::string name;
	std::string kind;
	std::string world;
	std::string town;
	int x = 0;
	int y = 0;
	// Live unit facing angle in 1/4096 turn units (0..4095). Derived from the
	// physical unit; zero for actors without a live unit. Not part of the
	// headless state hash because headless actors do not simulate a facing.
	int angle = 0;
	int armor = 0;
	int max_armor = 0;
	bool has_unit = false;
	int energy = 0;
	int max_energy = 0;
	int oxygen = 0;
	int max_oxygen = 0;
	int volume = 0;
	int max_volume = 0;
	std::string mech;
	int mech_type = -1;
	int credits = 0;
	Inventory inventory;
	std::vector<ItemInstance> items;
};

struct ActorNeighbor {
	std::uint32_t id = 0;
	int distance = 0;
};

// Same-world Euclidean radius query over an id-sorted actor map. The source is
// excluded; results are ordered by distance then id. Unknown sources and
// negative radii return an empty list.
std::vector<ActorNeighbor> FindNeighbors(
	const std::map<std::uint32_t, ActorState> &actors,
	std::uint32_t source_id,
	int radius
);

// NPC role preparation: killer spawn needs the bunch kill flag, fewer than two
// active killers and a sleeping actor.
bool KillerEligible(bool bunch_kill_flag, int killer_count, bool sleeping);

enum class CaravanCargo {
	None,
	Artifact,
	MechosPart,
};

// Caravan cargo preference: only caravan mechs in a live bunch take cargo, and
// artifacts win over mech parts.
CaravanCargo ChooseCaravanCargo(
	bool caravan_mech,
	bool bunch_unable,
	bool has_artifact,
	bool has_part
);

constexpr int kDollyTailLen = 10;
constexpr int kDollyTailPeriod = 20;
constexpr int kDollyCirtRange = 32000;
constexpr int kDollyCirtRadius = 4096;

struct DollyStep {
	int x = 0;
	int y = 0;
	int tail_slot = 0;
	int tail_index = 0;
	int tail_counter = 0;
	bool tail_marked = false;
};

// Moves a dolly by `speed` with the legacy power-of-two world wrap and advances
// its tail marker state. The caller still rolls RND(128) for a speed change.
DollyStep AdvanceDolly(
	int x,
	int y,
	int x_speed,
	int y_speed,
	int world_width,
	int world_height,
	int tail_index,
	int tail_counter
);

// Dolly quant guard: status 0 runs, CATCH/UNABLE (1/2) idle, any other value
// is the legacy "DAST IN MEMORY" abort.
enum class DollyQuantMode {
	Idle,
	Abort,
	Move,
};

DollyQuantMode DecideDollyQuant(int status);

// Active-dolly target choice. The caller picks the nearest empty conlarver and
// passes its distance and radius; distances at or above 80 mean wander.
enum class DollyTargetMode {
	Wander,
	Approach,
	Catch,
};

DollyTargetMode DecideDollyTarget(bool target_found, int distance, int target_radius);

// Cirt capture strength 0..7 from the closest tail point, packed at
// `dolly_index * 3`. Arrays contain `count` x/y pairs.
int DollyCirtStrength(
	const int *tail_x,
	const int *tail_y,
	int count,
	int x,
	int y,
	int dolly_index
);

// One cirt container sold in an escave. Stage dolly indices are zero-based and
// `dolly_index_count` is the legacy DollyIndex (indices 1..count-1 can count as
// bad). `abort_on_good` maps dgAbortStatus.
struct CirtContainerScore {
	int good = 0;
	int bad = 0;
	int cool_index = 0;
	int strength = 0;
	bool accepted = false;
};

CirtContainerScore ScoreCirtContainer(
	int param1,
	int param2,
	const int *stage_dolly_indices,
	int stage_count,
	int current_dolly_index,
	int dolly_index_count,
	bool abort_on_good
);

constexpr int kFlyFarmerFirstTime = 200;
constexpr int kFlyFarmerLive = 5400;
constexpr int kFlyCornDelta = 512;

struct FlyFarmerStep {
	int x = 0;
	int y = 0;
	int timer = 0;
	bool corn_check = false;
	bool remove_check = false;
};

// Moves a fly farmer and advances its lifetime. `corn_check` means the caller
// should roll RND(144) before calling GrowCorn; `remove_check` means the caller
// should roll RND(10) and remove on zero, otherwise removal is unconditional.
FlyFarmerStep AdvanceFlyFarmer(
	int x,
	int y,
	int x_speed,
	int y_speed,
	int world_width,
	int world_height,
	int timer,
	bool corn
);

struct FlyFarmerQuantDecision {
	bool grow_corn = false;
	bool remove_target = false;
	bool change_speed = false;
};

// Post-move actions. Callers only roll RND(144) when `corn_check` is set and
// RND(10) when `remove_check` is set, matching the legacy short-circuit.
FlyFarmerQuantDecision DecideFlyFarmerQuant(
	const FlyFarmerStep &step,
	bool grow_roll_zero,
	bool remove_roll_zero,
	bool speed_roll_zero
);

// Town passenger wait: increment while non-zero, then apply the RND(5) and
// RND(3) resets and the final >3 reset. The callback is only invoked when the
// legacy short-circuit reaches the corresponding RND.
template <typename Roll>
int AdvancePassengerWait(int wait, Roll roll) {
	if (wait) {
		++wait;
	}
	if (wait > 1 && roll(5) == 0) {
		wait = 0;
	}
	if (wait > 2 && roll(3) == 0) {
		wait = 0;
	}
	if (wait > 3) {
		wait = 0;
	}
	return wait;
}

// uvsEscave::QuantChange marks a mech as used when its type is at most
// MAX_MECHOS_MAIN/2 + counter.
bool MechUsableForQuest(int mech_type, int counter, int main_half);

// Adds roll+1 and caps a carried corn stack at 10.
int CornStackAmount(int current, int roll);

// Nearby vangers accept corn: not the player or a player slave, moving, and
// bunch slaves only for the beebo color.
bool FlyFarmerCanReceiveCorn(
	bool is_vanger,
	bool same_world,
	bool is_player,
	bool is_player_slave,
	bool is_moving,
	bool is_bunch_slave,
	bool bunch_color_is_beebo,
	bool nearby
);

// One 4-bit world hop from the legacy ChainMap linkage word. Hop indexes
// outside 0..7 return 0.
int WorldRouteHop(unsigned int linkage, int hop_index);

// uvsVanger::buildWay main-world hops. Stops at `to_world`, treats hops outside
// `world_count` as the destination, and starts at `first_hop` (0 normally, 1
// when an auxiliary source world already occupies order slot 0).
int PlanWorldRoute(
	unsigned int linkage,
	int from_world,
	int to_world,
	int world_count,
	int first_hop,
	int *route,
	int route_capacity
);

enum class CirtChaseOutcome {
	Blocked,
	Chase,
	Capture,
	Retreat,
};

// Cirt chase decision. Callers only evaluate the RND(10) roll in the caught
// branch, matching the legacy short-circuit.
CirtChaseOutcome DecideCirtChase(
	bool harvest_mech,
	int dolly_world,
	bool dolly_caught,
	int killer_count,
	bool roll_zero
);

// Static world graph plus actor/shop state. It mirrors the parts of the uvs
// universe that gameplay scripts need: worlds, escaves/spots, passages and
// per-town shops. It deliberately owns no renderer, physics or network state.
class Universe {
  public:
	void Clear();

	bool AddWorld(UniverseWorld world, std::string *error = nullptr);
	bool AddTown(UniverseTown town, std::string *error = nullptr);
	bool AddPassage(UniversePassage passage, std::string *error = nullptr);
	bool AddActor(ActorState actor, std::string *error = nullptr);
	bool RemoveActor(std::uint32_t id);

	const std::vector<UniverseWorld> &Worlds() const noexcept {
		return worlds_;
	}
	const std::vector<UniverseTown> &Towns() const noexcept {
		return towns_;
	}
	const std::vector<UniversePassage> &Passages() const noexcept {
		return passages_;
	}
	const std::vector<std::uint32_t> &ActorOrder() const noexcept {
		return actor_order_;
	}
	const std::map<std::string, Shop> &Shops() const noexcept {
		return shops_;
	}
	std::map<std::string, Shop> &Shops() noexcept {
		return shops_;
	}

	const UniverseWorld *FindWorld(std::string_view name) const;
	const UniverseTown *FindTown(std::string_view name) const;
	const UniversePassage *FindPassage(std::string_view from, std::string_view to) const;
	const Shop *FindShop(std::string_view town) const;
	Shop *FindShop(std::string_view town);
	const ActorState *FindActor(std::uint32_t id) const;
	ActorState *FindActor(std::uint32_t id);

	bool EnterTown(std::uint32_t actor_id, std::string_view town, std::string *error = nullptr);
	bool
	Travel(std::uint32_t actor_id, std::string_view target_world, std::string *error = nullptr);

	// Queues an off-screen order. Move applies on the next AdvanceOrders call;
	// EnterTown and Travel move one passage leg per advance. A target that is
	// already current is accepted as a no-op and does not queue an order.
	bool OrderMove(
		std::uint32_t actor_id,
		int x,
		int y,
		std::string *error = nullptr
	);
	bool OrderEnterTown(
		std::uint32_t actor_id,
		std::string_view town,
		std::string *error = nullptr
	);
	bool OrderTravel(
		std::uint32_t actor_id,
		std::string_view target_world,
		std::string *error = nullptr
	);

	// Applies one step for every pending order. Completed and stale orders are
	// removed. Returns false on a missing route/passage; the failing order is
	// kept for diagnostics.
	bool AdvanceOrders(std::string *error = nullptr);

	const std::vector<UniverseOrder> &Orders() const noexcept {
		return orders_;
	}

	// Deterministic hash of the full universe state, including pending orders.
	// Used by replay/scale harnesses; it is not part of gameplay.
	std::uint64_t StateHash() const noexcept;

  private:
	bool FindRoute(
		std::string_view from,
		std::string_view to,
		std::vector<std::string> *route
	) const;

	std::vector<UniverseWorld> worlds_;
	std::vector<UniverseTown> towns_;
	std::vector<UniversePassage> passages_;
	std::map<std::string, std::size_t> world_names_;
	std::map<std::string, std::size_t> town_names_;
	std::map<std::string, Shop> shops_;
	std::map<std::uint32_t, ActorState> actors_;
	std::vector<std::uint32_t> actor_order_;
	std::vector<UniverseOrder> orders_;
};

} // namespace vangers::core

#endif // VANGERS_CORE_UNIVERSE_H
