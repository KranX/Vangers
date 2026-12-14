local good = vangers.api.require("good")
assert(type(good) == "table" and good.name == "good", "dependency value")
vangers.mod_probe = vangers.mod_probe or {}
vangers.mod_probe.dependent = (vangers.mod_probe.dependent or 0) + 1
return { name = "dependent" }
