# Modding and extension guide

Status: current extension surface. The runtime already loads trusted Lua
modules; per-mod isolated environments and `mod.toml` discovery are planned
and are tracked separately in `checklist.md` (`MOD-02`..`MOD-06`).

## 1. What a mod can do today

A mod is a directory of Lua files loaded from the trusted script root through
`vangers.require` or an explicit host manifest. It can:

- add rule modules under `vangers.rules.*` and call them from game or AI code;
- subscribe to typed events (`vangers.events`) and register tick timers;
- persist small values through `vangers.save` (only data values, no functions);
- add headless scenarios/tests by extending a harness script;
- use `vangers.api_version` to reject incompatible runtimes.

It cannot write files, start processes, read wall-clock time, access raw C++
pointers, or draw/play directly. Rendering, input, audio playback, resource IO
and network transport stay in C++.

## 2. Layout

```text
mods/<name>/
  mod.toml          # planned manifest; not loaded yet
  init.lua          # module entry point
  rules/*.lua       # pure decision helpers
  data/*.lua        # read-only content tables
  tests/*.lua       # optional authored scenarios
```

Until the manifest loader lands, register the entry module through the host
manifest:

```text
mod.example.init
```

and load it with `vangers.require("mod.example.init")`. Dotted module names map
to rooted `.lua` paths unless a host manifest registered an explicit path.

## 3. Entry point

```lua
local mod = {}

function mod.install()
	if vangers.api_version < 1 then
		return false, "requires API v1"
	end
	vangers.events.on("world.tick", function()
		-- keep callbacks small and deterministic
	end)
	return true
end

return mod
```

Rules should be pure functions with explicit inputs and outputs, not hidden
global state. A mod MUST be safe to execute twice: reloads clear subscriptions
and timers, then re-run files.

## 4. Naming and compatibility

- Prefix every global table with the mod name: `vangers.mods.example`.
- Persist namespaced keys such as `mod.example.enabled`.
- Treat `vangers.data` records as immutable copies.
- Check `vangers.api_version` before using newer helpers.
- Do not replace host modules or write into `vangers.data`.

`ScriptHost::DisableModule` refuses to disable an already loaded module because
its callbacks and timers cannot be removed safely. Plan configuration changes
for a controlled reload or the next session. Failed module loads are cached and
reported until `EnableModule` retries them.

## 5. Testing

Run the rule module through the same shadow pattern as built-in code:

1. a pure Lua implementation;
2. a C++ core reference when the rule replaces engine behavior;
3. deterministic inputs covering boundaries and error paths;
4. save/replay tests when the module persists state;
5. `ctest` on both MSYS2 and MSVC/Ninja builds.

## 6. Safety rules

- No `io`, `os`, `package`, `debug`, `require` of arbitrary files or C modules.
- No unbounded loops; the VM has an instruction budget.
- No direct audio/render calls; request effects through the host.
- Keep per-mod data small; `vangers.save` rejects functions and userdata.
- A mod that fails to load must not prevent other modules from loading.
