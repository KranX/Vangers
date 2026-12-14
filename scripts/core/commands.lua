-- Generic validated command queue for gameplay scripts.
--
-- Hosts still own the authoritative command buffers (live: vangers.world.command,
-- headless: vangers.world). This module adds one predictable batch API on top of
-- any host command table:
--
--   vangers.api.require("core/commands")
--   local queue = vangers.commands.new(vangers.world.command)
--   assert(queue:add_item(actor_id, "RUBBOX", 1))
--   local results = queue:flush()
--
-- Validation here mirrors the cheap queue-time checks of the live bridge.
-- Full state checks (actor exists, stock, slot space, network mode) stay in the
-- host and are reported by flush results or the host's CommandResults().
vangers.commands = vangers.commands or {}
local commands = vangers.commands

local DEFAULT_LIMIT = 64
local MAX_NAME = 64
local MAX_ITEMS = 100
local MAX_RESOURCE = 1000000
local COORD_LIMIT = 1000000

commands.DEFAULT_LIMIT = DEFAULT_LIMIT

local function is_integer(value)
	return math.type(value) == "integer"
end

local function check_actor(value)
	if not is_integer(value) or value < 1 then
		return nil, "actor_id must be a positive integer"
	end
	return value
end

local function check_name(value, label)
	if type(value) ~= "string" or #value == 0 then
		return nil, label .. " must be a non-empty string"
	end
	if #value > MAX_NAME then
		return nil, label .. " must be at most " .. MAX_NAME .. " bytes"
	end
	if string.find(value, "\0", 1, true) then
		return nil, label .. " must not contain NUL"
	end
	return value
end

local function check_item_count(value)
	if not is_integer(value) or value < 1 or value > MAX_ITEMS then
		return nil, "item count must be an integer in 1.." .. MAX_ITEMS
	end
	return value
end

local function check_stage(value)
	if not is_integer(value) or value < 0 or value > 15 then
		return nil, "bunch stage must be an integer in 0..15"
	end
	return value
end

local function check_resource(value)
	if not is_integer(value) or value < 0 or value > MAX_RESOURCE then
		return nil, "resource value must be an integer in 0.." .. MAX_RESOURCE
	end
	return value
end

local function check_coord(value, label)
	if not is_integer(value) or value < -COORD_LIMIT or value > COORD_LIMIT then
		return nil, label .. " must be an integer in -" .. COORD_LIMIT ..
			".." .. COORD_LIMIT
	end
	return value
end

local function check_actor_item_count(actor_id, item, count)
	local actor, err = check_actor(actor_id)
	if actor == nil then
		return nil, err
	end
	local name, name_err = check_name(item, "item")
	if name == nil then
		return nil, name_err
	end
	local amount, amount_err = check_item_count(count)
	if amount == nil then
		return nil, amount_err
	end
	return { actor_id = actor, item = name, count = amount }
end

local function check_actor_mech(actor_id, mech)
	local actor, err = check_actor(actor_id)
	if actor == nil then
		return nil, err
	end
	local name, name_err = check_name(mech, "mech")
	if name == nil then
		return nil, name_err
	end
	return { actor_id = actor, mech = name }
end

local function check_actor_mech_count(actor_id, mech, count)
	local actor, err = check_actor(actor_id)
	if actor == nil then
		return nil, err
	end
	local name, name_err = check_name(mech, "mech")
	if name == nil then
		return nil, name_err
	end
	local amount, amount_err = check_item_count(count)
	if amount == nil then
		return nil, amount_err
	end
	return { actor_id = actor, mech = name, count = amount }
end

local function check_actor_stage(actor_id, stage)
	local actor, err = check_actor(actor_id)
	if actor == nil then
		return nil, err
	end
	local value, value_err = check_stage(stage)
	if value == nil then
		return nil, value_err
	end
	return { actor_id = actor, count = value }
end

local function check_actor_resource(actor_id, value)
	local actor, err = check_actor(actor_id)
	if actor == nil then
		return nil, err
	end
	local amount, amount_err = check_resource(value)
	if amount == nil then
		return nil, amount_err
	end
	return { actor_id = actor, count = amount }
end

local function check_actor_move(actor_id, x, y)
	local actor, err = check_actor(actor_id)
	if actor == nil then
		return nil, err
	end
	local px, x_err = check_coord(x, "x")
	if px == nil then
		return nil, x_err
	end
	local py, y_err = check_coord(y, "y")
	if py == nil then
		return nil, y_err
	end
	return { actor_id = actor, x = px, y = py }
end

local function check_actor_destination(actor_id, target)
	local actor, err = check_actor(actor_id)
	if actor == nil then
		return nil, err
	end
	local name, name_err = check_name(target, "destination")
	if name == nil then
		return nil, name_err
	end
	return { actor_id = actor, target = name }
end

local specs = {}

for _, name in ipairs({
	"add_item",
	"remove_item",
	"buy",
	"sell",
	"restock_item",
	"assort_item",
}) do
	specs[name] = { arity = 3, check = check_actor_item_count }
end

for _, name in ipairs({ "buy_mech", "sell_mech" }) do
	specs[name] = { arity = 2, check = check_actor_mech }
end

specs.restock_mech = { arity = 3, check = check_actor_mech_count }

specs.set_stage = { arity = 2, check = check_actor_stage }
specs.set_energy = { arity = 2, check = check_actor_resource }
specs.set_oxygen = { arity = 2, check = check_actor_resource }
specs.move = { arity = 3, check = check_actor_move }

for _, name in ipairs({
	"enter_town",
	"travel",
	"universe_enter_town",
	"universe_travel",
}) do
	specs[name] = { arity = 2, check = check_actor_destination }
end

local function invoke(backend, command_type, args)
	local callback = backend[command_type]
	if type(callback) ~= "function" then
		return false, "backend does not implement " .. command_type
	end

	local ok, applied, err = pcall(callback, table.unpack(args, 1, args.n))
	if not ok then
		return false, "command backend error: " .. tostring(applied)
	end

	if type(applied) == "table" then
		return applied.applied and true or false, applied.error or ""
	end
	if applied then
		return true, ""
	end
	return false, err or "command backend rejected the command"
end

local queue_methods = {}

function queue_methods.set_backend(self, backend)
	if backend ~= nil and type(backend) ~= "table" then
		error("command backend must be a table or nil", 2)
	end
	self.backend = backend
	return true
end

function queue_methods.size(self)
	return #self.pending
end

function queue_methods.clear(self)
	self.pending = {}
	return true
end

function queue_methods.results(self)
	return self._results
end

function queue_methods.clear_results(self)
	self._results = {}
	return true
end

function queue_methods.flush(self)
	if self.backend == nil then
		return nil, "command backend is not set"
	end

	local results = {}
	for index = 1, #self.pending do
		local entry = self.pending[index]
		local applied, err = invoke(self.backend, entry.type, entry.args)
		local result = {
			type = entry.type,
			applied = applied,
			error = err,
		}
		for key, value in pairs(entry.fields) do
			result[key] = value
		end
		results[index] = result
	end

	self.pending = {}
	self._results = results
	return results
end

local queue_mt = {}

queue_mt.__index = function(self, key)
	local method = queue_methods[key]
	if method ~= nil then
		return method
	end
	if specs[key] ~= nil then
		return function(queue, ...)
			return commands.push(queue, key, ...)
		end
	end
	return nil
end

queue_mt.__len = function(self)
	return #self.pending
end

local function enqueue(self, command_type, ...)
	local spec = specs[command_type]
	if spec == nil then
		return false, "unknown command type: " .. tostring(command_type)
	end
	if select("#", ...) ~= spec.arity then
		return false, string.format(
			"%s expects %d arguments",
			command_type,
			spec.arity
		)
	end
	local fields, err = spec.check(...)
	if fields == nil then
		return false, err
	end
	if #self.pending >= self.limit then
		return false, "command queue is full"
	end
	self.pending[#self.pending + 1] = {
		type = command_type,
		args = table.pack(...),
		fields = fields,
	}
	return true
end

function commands.new(backend, options)
	if backend ~= nil and type(backend) ~= "table" then
		error("command backend must be a table or nil", 2)
	end
	options = options or {}
	local limit = options.limit or DEFAULT_LIMIT
	if not is_integer(limit) or limit < 1 then
		error("command queue limit must be a positive integer", 2)
	end
	return setmetatable({
		backend = backend,
		limit = limit,
		pending = {},
		_results = {},
	}, queue_mt)
end

function commands.push(queue, command_type, ...)
	return enqueue(queue, command_type, ...)
end

function commands.validate(command_type, ...)
	local spec = specs[command_type]
	if spec == nil then
		return nil, "unknown command type: " .. tostring(command_type)
	end
	if select("#", ...) ~= spec.arity then
		return nil, string.format(
			"%s expects %d arguments",
			command_type,
			spec.arity
		)
	end
	return spec.check(...)
end

function commands.is_known(command_type)
	return specs[command_type] ~= nil
end

function commands.names()
	local names = {}
	for name in pairs(specs) do
		names[#names + 1] = name
	end
	table.sort(names)
	return names
end
