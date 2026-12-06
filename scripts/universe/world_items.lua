-- World item generation rules from uvsWorld::generate_item. Treasure items
-- are skipped; ammo stacks to 20, weapons spawn one at a time. The first half
-- of a stack is placed in spots, the rest in escaves.
vangers.universe = vangers.universe or {}
vangers.universe.world_items = vangers.universe.world_items or {}

function vangers.universe.world_items.resolve_count(
	is_treasure,
	is_ammo,
	is_weapon,
	base_count
)
	assert(type(is_treasure) == "boolean", "is_treasure must be a boolean")
	assert(type(is_ammo) == "boolean", "is_ammo must be a boolean")
	assert(type(is_weapon) == "boolean", "is_weapon must be a boolean")
	assert(math.type(base_count) == "integer", "base count must be an integer")

	if is_treasure or base_count <= 0 then
		return 0
	end
	if is_ammo then
		return 20
	end
	if is_weapon then
		return 1
	end
	return base_count
end

function vangers.universe.world_items.at_escave(index, count)
	assert(math.type(index) == "integer", "index must be an integer")
	assert(math.type(count) == "integer", "count must be an integer")
	return index >= 0 and index >= count // 2
end
