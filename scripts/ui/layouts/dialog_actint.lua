-- Live escave dialog overlay. The phrase text and the answer rows stay native
-- ActInt data: `ui/panels/dialog_answers` already owns the prefix/answer/postfix
-- grouping and the CP866 round-trip. This layout binds the answer InfoPanel and
-- the native fncMenuSet (qMenu) so the layout owns the structure and hit boxes
-- while ActInt keeps drawing the phrase, the menu rows and the selection.
return [=[
name = "dialog_actint"
width = 800
height = 600

[[widgets]]
id = "answer_panel"
kind = "legacy_actint"
x = 116
y = 13
w = 580
h = 100
legacy_actint_panel_type = 2
focusable = false

[[widgets]]
id = "answer_menu"
kind = "legacy_actint"
x = 146
y = 510
w = 509
h = 58
legacy_actint_quest_menu = 1
focusable = false
]=]
