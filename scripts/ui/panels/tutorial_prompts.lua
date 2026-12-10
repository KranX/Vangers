-- Native ActInt tutorial prompts, keyed by the original button/indicator IDs.
-- The text itself stays in the shared UI catalog so it follows the selected
-- language; the C++ prompt bridge asks this module for the catalog key and
-- falls back to the compiled .uib string when scripting is off.
vangers.ui = vangers.ui or {}
local prompts = vangers.ui.tutorial_prompts or {}
vangers.ui.tutorial_prompts = prompts

prompts.keys = {
	[83] = "tutorial.inventory", -- B_MODE, inventory on/off
	[5] = "tutorial.open", -- B_INF0, open/enter
	[2001] = "tutorial.pickup_weapons", -- ACI_WPN_PICKUP_BUTTON
	[2002] = "tutorial.pickup_items", -- ACI_ITM_PICKUP_BUTTON
	[2] = "tutorial.energy", -- IND_NRG
	[3] = "tutorial.load", -- IND_LOAD
	[6] = "tutorial.device", -- IND_DVC
	[7] = "tutorial.spiral", -- IND_SPIRAL
}

function prompts.key(id)
	return prompts.keys[id]
end

return prompts
