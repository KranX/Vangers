#include "shop_rules.h"

namespace vangers::core {

int PoponkaQuantity(int poponka_max) {
	return poponka_max > 0 ? poponka_max - 1 : 0;
}

int ClampBuyCounter(int buy, int count, int quantity) {
	const int next = buy - count;
	return next > quantity ? quantity : next;
}

int NextPoponkaIndex(int index, int skip, int poponka_max) {
	if (poponka_max <= 0) {
		return 0;
	}
	++index;
	if (index == skip) {
		++index;
	}
	if (index >= poponka_max) {
		index = 0;
	}
	return index;
}

ShopItemPrice ComputeShopItemPrice(const ShopItemPriceInput &input) {
	ShopItemPrice result;
	result.buy = input.base_buy;
	result.sell = input.base_sell;

	const int mq = input.mq > 0 ? input.mq : 1;
	switch (input.status) {
	case ShopItemWeapon:
	case ShopItemDevice:
		if (input.terminator) {
			result.buy *= input.param2;
			result.sell *= input.param2;
		}
		result.buy = static_cast<int>(
			(result.buy * 1.5 * input.cq + result.buy * (mq - input.cq)) / mq
		);
		result.sell = static_cast<int>(
			(result.sell * input.cq + result.sell * 0.5 * (mq - input.cq)) / mq
		);
		break;
	case ShopItemAmmo:
		result.buy *= input.param2;
		result.sell *= input.param2;
		result.buy = static_cast<int>(
			(result.buy * 1.5 * input.cq + result.buy * (mq - input.cq)) / mq
		);
		result.sell = static_cast<int>(
			(result.sell * input.cq + result.sell * 0.5 * (mq - input.cq)) / mq
		);
		break;
	case ShopItemGoods:
		result.buy = result.buy * (100 + input.goods_coefficient - 5) / 100;
		result.sell = result.sell * (100 + input.goods_coefficient - 5) / 100;
		break;
	default:
		break;
	}

	if (input.network) {
		return result;
	}

	double t = (input.dominance + input.add_dominance) / 100.0;
	if (t > 1.0) {
		t = 1.0;
	} else if (t < -1.0) {
		t = -1.0;
	}
	if (t > 0.0) {
		const int dt = (result.buy - result.sell) / 2;
		result.buy = static_cast<int>(result.buy - t * dt);
		result.sell = static_cast<int>(result.sell + t * dt);
	} else {
		result.buy = static_cast<int>(result.buy * (1.0 - t));
		result.sell = static_cast<int>(result.sell * (1.0 + t));
	}

	if (result.sell == 0) {
		result.sell = 1;
	}
	if (result.buy == 0) {
		result.buy = 1;
	}
	if (result.sell > result.buy) {
		result.sell = result.buy;
	}
	if (input.dead_world) {
		result.buy = 0;
		result.sell = 0;
	}
	return result;
}

bool MayOfferTabuTask(
	int world,
	int nymbos_total,
	int phlegma_total,
	int heroin_total,
	int shrub_total,
	int poponka_total,
	int toxick_total,
	bool all_items,
	bool network
) {
	if (network) {
		return false;
	}
	int may_tabu = all_items ? 2 : 0;
	switch (world) {
	case 0:
		may_tabu += nymbos_total + phlegma_total;
		break;
	case 1:
		may_tabu += heroin_total + shrub_total;
		break;
	case 2:
		may_tabu += poponka_total + toxick_total;
		break;
	default:
		break;
	}
	return may_tabu > 1;
}

bool MayOfferPassenger(bool all_items, int tabu_task_good, bool passenger_wait) {
	if (passenger_wait) {
		return false;
	}
	return all_items || tabu_task_good > 0;
}

int PassengerItemForWorld(int world) {
	switch (world) {
	case 0:
		return PassengerItemEleepod;
	case 1:
		return PassengerItemBeeboorat;
	case 2:
		return PassengerItemZeex;
	default:
		return PassengerItemNone;
	}
}

namespace {

ExportPrice ApplyCycleBracket(int buy, int sell, int cq, int mq) {
	ExportPrice price;
	price.buy = buy;
	price.sell = sell;
	if (mq == 0) {
		return price;
	}
	price.buy = static_cast<int>(
		(price.buy * 1.5 * cq + price.buy * (mq - cq)) / mq
	);
	price.sell = static_cast<int>(
		(price.sell * cq + price.sell * 0.5 * (mq - cq)) / mq
	);
	return price;
}

} // namespace

ExportPrice AdjustDeviceExportPrice(
	int buy,
	int sell,
	int param2,
	int default_param2,
	bool terminator,
	bool network,
	int cirt_q,
	int cirt_max
) {
	ExportPrice price;
	price.buy = buy;
	price.sell = sell;
	if (terminator) {
		price.buy *= param2;
		price.sell *= param2;
	} else if (default_param2 != 0) {
		price.buy -= ((default_param2 - param2) * price.buy) / (default_param2 * 2);
		price.sell -= ((default_param2 - param2) * price.sell) / (default_param2 * 2);
	}
	if (!network) {
		return ApplyCycleBracket(price.buy, price.sell, cirt_q, cirt_max);
	}
	return price;
}

ExportPrice AdjustAmmoExportPrice(
	int buy,
	int sell,
	int param2,
	bool network,
	int cirt_q,
	int cirt_max
) {
	ExportPrice price;
	price.buy = buy * param2;
	price.sell = sell * param2;
	if (!network) {
		return ApplyCycleBracket(price.buy, price.sell, cirt_q, cirt_max);
	}
	return price;
}

ExportPrice AdjustExportDominance(int buy, int sell, int dominance) {
	double t = static_cast<double>(dominance) / 100.0;
	if (t > 1.0) {
		t = 1.0;
	}
	if (t < -1.0) {
		t = -1.0;
	}
	ExportPrice price;
	price.buy = buy;
	price.sell = sell;
	if (t > 0.0) {
		const double dt = (price.buy - price.sell) / 2.0;
		price.buy = static_cast<int>(price.buy - t * dt);
		price.sell = static_cast<int>(price.sell + t * dt);
	} else {
		price.buy = static_cast<int>(price.buy * (1.0 - t));
		price.sell = static_cast<int>(price.sell * (1.0 + t));
	}
	if (price.sell > price.buy) {
		price.sell = price.buy;
	}
	return price;
}

ExportPrice FinalizeExportPrice(int buy, int sell, bool rotten, bool dead_world) {
	ExportPrice price;
	price.buy = buy == 0 ? 1 : buy;
	price.sell = sell == 0 ? 1 : sell;
	if (rotten || dead_world) {
		price.buy = 0;
		price.sell = 0;
	}
	return price;
}

int ApplyExportTradeCoefficient(int sell, int coef) {
	if (coef) {
		return sell / (1 << (coef - 1));
	}
	return sell * 2;
}

MechosConstructorDecode DecodeMechosConstructor(int type, int first_constructor) {
	MechosConstructorDecode decode;
	decode.type = type;
	if (type < first_constructor) {
		return decode;
	}
	const int packed = type - first_constructor;
	decode.type = first_constructor + (packed >> 2);
	decode.constructor = packed & 3;
	decode.is_constructor = true;
	return decode;
}

ShopImportDecision PlanShopImport(
	bool goods,
	bool conlarver,
	bool dead_world,
	bool passenger_good
) {
	ShopImportDecision decision;
	decision.create_item = !goods;
	decision.copy_params = !goods && (conlarver || dead_world);
	decision.reset_passenger_wait = goods && passenger_good;
	return decision;
}

PassengerTargetKind PassengerTargetKindForWorld(int world) {
	switch (world) {
	case 0:
		return PassengerTargetKind::FirstSpot;
	case 1:
		return PassengerTargetKind::RandomSpot;
	case 2:
		return PassengerTargetKind::EscaveOrSpot;
	default:
		return PassengerTargetKind::None;
	}
}

bool PassengerTargetPrefersEscave(int world_id, bool second_roll) {
	return second_roll && world_id != 2;
}

bool ShopWeaponRestock(bool missing, bool item_here, bool roll3_zero) {
	return missing && item_here && roll3_zero;
}

int ShopAmmoRestockCount(int roll10) {
	return 4 + roll10;
}

std::vector<ShopStockEntry> BuildShopStockPlan(
	const std::vector<ShopStockRequest> &requests,
	int world_index,
	int poponka_max,
	int poponka_id
) {
	std::vector<ShopStockEntry> plan;
	for (const ShopStockRequest &request : requests) {
		int bottle = 0;
		for (int i = 0; i < request.count; ++i) {
			ShopStockEntry entry;
			entry.type = request.type;
			entry.param1 = world_index << 16;
			if (request.poponka) {
				entry.param2 = bottle;
				bottle = NextPoponkaIndex(bottle, poponka_id, poponka_max);
			}
			plan.push_back(entry);
		}
	}
	return plan;
}

} // namespace vangers::core
