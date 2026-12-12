-- Live escave dialog overlay. The phrase text and the answer rows stay native
-- ActInt data: `ui/panels/dialog_answers` already owns the prefix/answer/postfix
-- grouping and the CP866 round-trip. The layout owns the phrase and answer
-- surfaces; C++ only checks that the native InfoPanel and fncMenuSet (qMenu)
-- are ready, while ActInt keeps drawing the phrase, the menu rows and the
-- selection.
return [=[
name = "dialog_actint"
width = 800
height = 600

[[widgets]]
id = "answer_panel"
kind = "panel"
x = 116
y = 13
w = 580
h = 100
focusable = false

[[widgets]]
id = "answer_menu"
kind = "panel"
x = 146
y = 510
w = 509
h = 58
focusable = false
]=]
