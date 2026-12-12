-- Dialog answer menu content. The dialog engine still supplies the phrase
-- text; this module owns the three legacy groups (prefix, answers, postfix)
-- and the answer codes.
vangers.ui = vangers.ui or {}

local dialog_answers = {}

-- Returns { { kind = 0|1|2, rows = { { text, code }, ... } }, ... }.
-- kind 0 is the optional prefix menu, 1 is the answer menu, 2 is the optional
-- postfix menu. Answer codes are the original zero-based indices.
function dialog_answers.groups(has_prefix, prefix, answers, has_postfix, postfix)
	local groups = {}
	if has_prefix then
		groups[#groups + 1] = {
			kind = 0,
			rows = { { text = prefix, code = 0 } },
		}
	end
	if #answers > 0 then
		local rows = {}
		for index, text in ipairs(answers) do
			rows[index] = { text = text, code = index - 1 }
		end
		groups[#groups + 1] = { kind = 1, rows = rows }
	end
	if has_postfix then
		groups[#groups + 1] = {
			kind = 2,
			rows = { { text = postfix, code = 0 } },
		}
	end
	return groups
end

-- Flat kind/text/code triples for ScriptEngine::CallDecision. The answers come
-- after the fixed arguments and their count is checked against `answer_count`.
function dialog_answers.decision(
	has_prefix,
	prefix,
	answer_count,
	has_postfix,
	postfix,
	...
)
	if math.type(answer_count) ~= "integer" or answer_count < 0 then
		error("answer_count must be a non-negative integer", 3)
	end
	local answers = { ... }
	if #answers ~= answer_count then
		error("dialog answer count mismatch", 3)
	end
	local flat = {}
	for _, group in ipairs(dialog_answers.groups(
		has_prefix,
		prefix,
		answers,
		has_postfix,
		postfix
	)) do
		for _, row in ipairs(group.rows) do
			flat[#flat + 1] = group.kind
			flat[#flat + 1] = row.text
			flat[#flat + 1] = row.code
		end
	end
	return table.unpack(flat, 1, #flat)
end

vangers.ui.dialog_answers = dialog_answers
return dialog_answers
