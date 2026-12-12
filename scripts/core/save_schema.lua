-- Versioned save records and one-step migrations on top of vangers.save.
-- Schemas are development contracts; the underlying value is a normal nested
-- table so VSS1 persists it without format changes.
vangers.save.schemas = vangers.save.schemas or {}
vangers.save.migrations = vangers.save.migrations or {}

local save = vangers.save

local function check_name(name)
	assert(type(name) == "string" and name ~= "", "save schema name must be a string")
	return name
end

local function check_version(version)
	assert(
		type(version) == "number" and version >= 1 and version % 1 == 0,
		"save schema version must be a positive integer"
	)
	return math.floor(version)
end

-- Registers the current schema version. Downgrades are rejected so an older
-- script cannot silently read newer data.
function save.schema(name, version)
	check_name(name)
	version = check_version(version)
	local current = save.schemas[name]
	if current == nil then
		save.schemas[name] = version
		return version
	end
	if version < current then
		error(
			"save schema " .. name .. " cannot downgrade from " .. current .. " to " .. version,
			2
		)
	end
	save.schemas[name] = version
	return version
end

-- Registers a migration from `from_version` to `from_version + 1`.
function save.migrate(name, from_version, migration)
	check_name(name)
	from_version = check_version(from_version)
	assert(type(migration) == "function", "save migration must be a function")
	save.migrations[name] = save.migrations[name] or {}
	save.migrations[name][from_version] = migration
	return from_version + 1
end

-- Stores `{ version = version, data = value }` under a save key.
function save.set_versioned(key, version, value)
	check_name(key)
	version = check_version(version)
	save.set(key, { version = version, data = value })
	return version
end

local function record_of(key)
	local record = save.get(key)
	if record == nil then
		return nil, nil
	end
	if type(record) ~= "table" or type(record.version) ~= "number" then
		-- Older scripts stored the raw value. Treat it as version 1.
		return 1, record
	end
	return math.floor(record.version), record.data
end

-- Returns the stored version, or nil when the key is absent.
function save.version(key)
	check_name(key)
	local version = record_of(key)
	return version
end

-- Reads a versioned record and applies one-step migrations until
-- `target_version`. Returns nil, nil when the key is absent.
function save.get_versioned(key, target_version, fallback)
	check_name(key)
	target_version = check_version(target_version)

	local version, data = record_of(key)
	if version == nil then
		return fallback, nil
	end
	if version > target_version then
		error(
			"save " .. key .. " has version " .. version ..
				" newer than target " .. target_version,
			2
		)
	end

	local migrations = save.migrations[key] or {}
	while version < target_version do
		local migration = migrations[version]
		if type(migration) ~= "function" then
			error(
				"save " .. key .. " has no migration from version " .. version,
				2
			)
		end
		data = migration(data)
		version = version + 1
	end
	return data, version
end
