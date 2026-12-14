vangers.module_trace = (vangers.module_trace or "") .. "manifest_root;"
vangers.api.require("manifest_dep")
return { name = "manifest_root" }
