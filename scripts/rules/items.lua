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

-- Device/effect timer: decrement while positive; the second result reports
-- expiry at zero. Mirrors core::TickItemTimer.
function vangers.rules.items.tick_timer(time)
	if time > 0 then
		time = time - 1
	end
	return time, time <= 0
end

-- Degradator hypnotise effect: half scale, integer division.
function vangers.rules.items.halve_scale(original_scale_size)
	return original_scale_size // 2
end
