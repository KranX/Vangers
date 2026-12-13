return [=[
name = "parameters_panel"
width = 152
height = 193

# The escave PARAMETERS overlay is an InfoPanel: five centered lines in the
# top-right function-menu area. Labels come from the UI text catalog, `value`
# names the live state field, and `highlight_at` keeps the original switch to
# the selected color at 100.
[[widgets]]
id = "panel"
kind = "info_panel"
x = 0
y = 0
w = 152
h = 193
font = 0

[[lines]]
text = "parameters.luck"
value = "luck"
highlight_at = 100

[[lines]]
text = ""

[[lines]]
text = "parameters.dominance"
value = "dominance"
highlight_at = 100
]=]
