-- Generated ML dataset schema checks (UI-14 phase 4).
--
-- The file is generated from the legacy actint/aci_ml.scr + ml_data*.inc
-- sources with the dev-only vangers_ui_content_ir tool. These checks pin the
-- schema and the canonical B-Zone speech-unlock fix (upstream a58af3ac) so the
-- runtime repair can be retired together with the compiled ML block.
vangers.api.require("data/toml")

local source = vangers.api.require("data/ml/escaves")
expect_true(type(source) == "string", "ML data module must return TOML text")
local data = vangers.content.toml.parse(source)

expect_equal(data.startup_time, 30)
expect_equal(data.shutdown_time, 50)
expect_equal(#data.datasets, 8)

-- Source counts per dataset (Podish, Incubator, VigBoo, Lampasso, Ogorod,
-- ZeePa, B-Zone, Spobs).
local expected_data = { 24, 23, 21, 22, 17, 21, 16, 0 }
local expected_events = { 49, 47, 82, 85, 46, 55, 37, 0 }
local expected_commands = { 190, 179, 568, 340, 179, 200, 129, 0 }
local expected_items = { 4, 4, 3, 12, 14, 7, 13, 0 }
local expected_sequences = { 10, 10, 10, 12, 10, 10, 12, 0 }

for index, dataset in ipairs(data.datasets) do
	expect_equal(dataset.id, index - 1)
	expect_equal(dataset.speech_channel >= 0, true)
	local entries = dataset.data or {}
	expect_equal(#entries, expected_data[index], "dataset " .. dataset.id .. " data")
	local events, commands = 0, 0
	for _, entry in ipairs(entries) do
		expect_true(type(entry.name) == "string")
		local entry_events = entry.events or {}
		events = events + #entry_events
		for _, event in ipairs(entry_events) do
			commands = commands + #(event.commands or {})
		end
	end
	expect_equal(events, expected_events[index], "dataset " .. dataset.id .. " events")
	expect_equal(commands, expected_commands[index], "dataset " .. dataset.id .. " commands")
	expect_equal(#(dataset.items or {}), expected_items[index], "dataset " .. dataset.id .. " items")
	expect_equal(
		#(dataset.sequences or {}),
		expected_sequences[index],
		"dataset " .. dataset.id .. " sequences"
	)
end

-- The B-Zone begin-speech event must unlock N1, N2 and R2 at the same timer as
-- the upstream data fix, so repair_bzone_speech_unlocks() is no longer needed.
local bzone = data.datasets[7]
local begin_event = nil
for _, entry in ipairs(bzone.data or {}) do
	for _, event in ipairs(entry.events or {}) do
		if event.startup == 0 then
			for _, key in ipairs(event.keys or {}) do
				if key == 2022 then
					begin_event = event
				end
			end
		end
	end
end
expect_true(begin_event ~= nil, "B-Zone begin-speech event")
local unlocks = {}
for _, command in ipairs(begin_event.commands or {}) do
	if command.code == 12 and command.start_time == 2 then
		unlocks[command.data0] = true
	end
end
expect_true(unlocks[0] == true, "B-Zone N1 unlock")
expect_true(unlocks[1] == true, "B-Zone N2 unlock")
expect_true(unlocks[16] == true, "B-Zone R2 unlock")

-- Sequence membership and the referenced event/mode are part of the schema.
local unlock_sequence = nil
for _, sequence in ipairs(data.datasets[1].sequences or {}) do
	if sequence.id == 8000 then
		unlock_sequence = sequence
	end
end
expect_true(unlock_sequence ~= nil, "Podish unlock sequence")
expect_equal(unlock_sequence.size, 1)
expect_equal(unlock_sequence.channel, 0)
expect_equal(unlock_sequence.drop_level[1], 3)
expect_equal(#unlock_sequence.members, 3)
expect_equal(unlock_sequence.members[1], 8001)
expect_equal(unlock_sequence.members[2], 8002)
expect_equal(unlock_sequence.members[3], 8003)
expect_equal(unlock_sequence.ids[1], 2022)
expect_equal(unlock_sequence.modes[1], 0)

-- Spobs is intentionally empty but still present for the dispatcher.
local spobs = data.datasets[8]
expect_equal(spobs.id, 7)
expect_nil(spobs.data)
