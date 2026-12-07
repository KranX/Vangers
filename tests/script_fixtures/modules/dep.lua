vangers.module_trace = (vangers.module_trace or "") .. "dep;"
dep_only = "dep-local"
assert(root_only == nil, "module globals must stay isolated")
return { name = "dep" }
