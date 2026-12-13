# Lua 5.4.8 runtime, vendored under lib/lua. The standalone interpreter and
# compiler are intentionally not built: Vangers embeds the library.
SET(LUA_SRC
	src/lapi.c
	src/lauxlib.c
	src/lbaselib.c
	src/lcode.c
	src/lcorolib.c
	src/lctype.c
	src/ldblib.c
	src/ldebug.c
	src/ldo.c
	src/ldump.c
	src/lfunc.c
	src/lgc.c
	src/linit.c
	src/liolib.c
	src/llex.c
	src/lmathlib.c
	src/lmem.c
	src/loadlib.c
	src/lobject.c
	src/lopcodes.c
	src/loslib.c
	src/lparser.c
	src/lstate.c
	src/lstring.c
	src/lstrlib.c
	src/ltable.c
	src/ltablib.c
	src/ltm.c
	src/lundump.c
	src/lutf8lib.c
	src/lvm.c
	src/lzio.c
)

ADD_LIBRARY(vangers_lua STATIC ${LUA_SRC})

TARGET_INCLUDE_DIRECTORIES(vangers_lua PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}/src"
)

# Lua is C89-compatible. Keep its warning policy separate from the game's
# W3/Werror settings; MSVC inherits /W3, GCC/Clang get -w.
IF(NOT MSVC)
	TARGET_COMPILE_OPTIONS(vangers_lua PRIVATE -w)
ENDIF()
