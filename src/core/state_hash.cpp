#include "state_hash.h"

namespace vangers::core {

void StateHasher::AddUInt32(std::uint32_t value) noexcept {
	for (int shift = 0; shift < 32; shift += 8) {
		AddByte(static_cast<std::uint8_t>((value >> shift) & 0xffu));
	}
}

void StateHasher::AddUInt64(std::uint64_t value) noexcept {
	for (int shift = 0; shift < 64; shift += 8) {
		AddByte(static_cast<std::uint8_t>((value >> shift) & 0xffu));
	}
}

void StateHasher::AddString(std::string_view value) noexcept {
	AddUInt32(static_cast<std::uint32_t>(value.size()));
	for (char character : value) {
		AddByte(static_cast<std::uint8_t>(character));
	}
}

void HashInventory(StateHasher &hash, const Inventory &inventory) {
	hash.AddUInt32(static_cast<std::uint32_t>(inventory.Items().size()));
	for (const auto &entry : inventory.Items()) {
		hash.AddString(entry.first);
		hash.AddInt(entry.second);
	}
}

void HashShop(StateHasher &hash, const Shop &shop) {
	hash.AddString(shop.Name());
	hash.AddInt(shop.CycleStage());

	hash.AddUInt32(static_cast<std::uint32_t>(shop.Items().size()));
	for (const auto &entry : shop.Items()) {
		const ShopItem &item = entry.second;
		hash.AddString(entry.first);
		hash.AddInt(item.price.buy);
		hash.AddInt(item.price.sell);
		hash.AddInt(item.stock);
		hash.AddInt(item.price_word);
		hash.AddInt(item.trade_price_word);
		hash.AddBool(item.demanded);
	}

	hash.AddUInt32(static_cast<std::uint32_t>(shop.Mechs().size()));
	for (const auto &entry : shop.Mechs()) {
		const ShopMech &mech = entry.second;
		hash.AddString(entry.first);
		hash.AddInt(mech.price.buy);
		hash.AddInt(mech.price.sell);
		hash.AddInt(mech.stock);
		hash.AddInt(mech.variant);
	}
}

void HashActor(StateHasher &hash, const ActorState &actor) {
	hash.AddUInt32(actor.id);
	hash.AddString(actor.name);
	hash.AddString(actor.kind);
	hash.AddString(actor.world);
	hash.AddString(actor.town);
	hash.AddInt(actor.x);
	hash.AddInt(actor.y);
	hash.AddInt(actor.armor);
	hash.AddInt(actor.max_armor);
	hash.AddBool(actor.has_unit);
	hash.AddInt(actor.energy);
	hash.AddInt(actor.max_energy);
	hash.AddInt(actor.oxygen);
	hash.AddInt(actor.max_oxygen);
	hash.AddInt(actor.volume);
	hash.AddInt(actor.max_volume);
	hash.AddString(actor.mech);
	hash.AddInt(actor.mech_type);
	hash.AddInt(actor.credits);
	HashInventory(hash, actor.inventory);

	hash.AddUInt32(static_cast<std::uint32_t>(actor.items.size()));
	for (const ItemInstance &item : actor.items) {
		hash.AddString(item.name);
		hash.AddInt(item.param1);
		hash.AddInt(item.param2);
	}
}

} // namespace vangers::core
