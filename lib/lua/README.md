# Lua 5.4.8

Vendored Lua runtime for the Vangers gameplay scripting subsystem.

- Upstream: https://www.lua.org/
- Version: 5.4.8, released 21 May 2025
- License: MIT, see `LICENSE`
- Source: official `lua-5.4.8.tar.gz`

Only the library sources are vendored. The standalone interpreter (`lua.c`)
and compiler (`luac.c`) are intentionally excluded: the game embeds Lua and
loads scripts through the VFS/Script Host API, not through the command line.

Update policy: keep the exact upstream version pinned; upgrade deliberately
with the scripting test suite and replay tests.
