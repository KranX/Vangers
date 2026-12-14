-- Live escave shop chrome. The item/matrix/AVI contents still belong to
-- ActInt; this definition owns the ten shop-page bitmap buttons and their
-- named actions.
local screen = vangers.api.require("ui/screen")

return screen.new("escave_shop_chrome", {
	weapons = function()
		return {}
	end,
	mechos = function()
		return {}
	end,
	items = function()
		return {}
	end,
	leave = function()
		return {}
	end,
	prev = function()
		return {}
	end,
	menu = function()
		return {}
	end,
	next = function()
		return {}
	end,
	cancel = function()
		return {}
	end,
	auto = function()
		return {}
	end,
	buy = function()
		return {}
	end,
})
