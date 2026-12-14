-- Dialog answer menu content from ui/panels/dialog_answers. The dialog engine
-- still supplies the phrases; this test pins the three legacy menu groups and
-- the zero-based answer codes.
vangers.api.require("ui/text")
local dialog_answers = vangers.api.require("ui/panels/dialog_answers")

test("dialog answers build prefix, questions and postfix groups", function()
	local groups = dialog_answers.groups(
		true,
		"Choose:",
		{ "Yes", "No", "Maybe" },
		true,
		"Thank you."
	)
	expect_equal(#groups, 3)
	expect_equal(groups[1].kind, 0)
	expect_equal(#groups[1].rows, 1)
	expect_equal(groups[1].rows[1].text, "Choose:")
	expect_equal(groups[1].rows[1].code, 0)

	expect_equal(groups[2].kind, 1)
	expect_equal(#groups[2].rows, 3)
	expect_equal(groups[2].rows[1].text, "Yes")
	expect_equal(groups[2].rows[1].code, 0)
	expect_equal(groups[2].rows[3].text, "Maybe")
	expect_equal(groups[2].rows[3].code, 2)

	expect_equal(groups[3].kind, 2)
	expect_equal(groups[3].rows[1].text, "Thank you.")
	expect_equal(groups[3].rows[1].code, 0)
end)

test("dialog answers keep empty optional groups out", function()
	local groups = dialog_answers.groups(false, "", { "Only answer" }, false, "")
	expect_equal(#groups, 1)
	expect_equal(groups[1].kind, 1)
	expect_equal(#groups[1].rows, 1)
	expect_equal(groups[1].rows[1].text, "Only answer")
end)

test("dialog answers keep a present but empty prefix menu", function()
	local groups = dialog_answers.groups(true, "", {}, true, "")
	expect_equal(#groups, 2)
	expect_equal(groups[1].kind, 0)
	expect_equal(groups[1].rows[1].text, "")
	expect_equal(groups[2].kind, 2)
	expect_equal(groups[2].rows[1].text, "")
end)

test("dialog answers decision flattens kind, text and code triples", function()
	local flat = {
		dialog_answers.decision(true, "Choose:", 2, false, "", "Yes", "No"),
	}
	expect_equal(#flat, 9)
	expect_equal(flat[1], 0)
	expect_equal(flat[2], "Choose:")
	expect_equal(flat[3], 0)
	expect_equal(flat[4], 1)
	expect_equal(flat[5], "Yes")
	expect_equal(flat[6], 0)
	expect_equal(flat[7], 1)
	expect_equal(flat[8], "No")
	expect_equal(flat[9], 1)
end)

test("dialog answers reject malformed decisions", function()
	expect_error(function()
		dialog_answers.decision(false, "", 2, false, "", "One")
	end)
	expect_error(function()
		dialog_answers.decision(false, "", -1, false, "")
	end)
end)
