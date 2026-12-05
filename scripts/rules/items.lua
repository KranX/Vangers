-- Item rules used by the data/shadow tests. This is the first migrated
-- gameplay formula; keep it small until the C++ shadow harness is green.
vangers.rules = vangers.rules or {}
vangers.rules.items = vangers.rules.items or {}

function vangers.rules.items.stowage(item_id)
	local item = vangers.data.item(item_id)
	if not item then
		return 0
	end
	return item.size * math.max(1, item.count)
end
