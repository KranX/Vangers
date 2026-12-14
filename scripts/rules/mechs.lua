-- Mech rules used by the data/shadow tests.
vangers.rules = vangers.rules or {}
vangers.rules.mechs = vangers.rules.mechs or {}

function vangers.rules.mechs.durability(mech_id)
	local mech = vangers.content.data.mech(mech_id)
	if not mech then
		return 0
	end
	return mech.max_armor + mech.max_energy + mech.max_oxigen
end
