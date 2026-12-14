vangers.module_trace = (vangers.module_trace or "") .. "root;"
root_only = "root-local"
vangers.api.require("dep")
assert(dep_only == nil, "dependency globals must not leak into the requiring module")
assert(root_only == "root-local", "module keeps its own globals")
return { name = "root", local_value = root_only }
