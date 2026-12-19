include_directories(
	"${PROJECT_SOURCE_DIR}/lib/xtool"
	"${PROJECT_SOURCE_DIR}/lib/xgraph"
	"${PROJECT_SOURCE_DIR}/lib/xsound"
)

ADD_SUBDIRECTORY("core")

IF(VANGERS_SCRIPTING)
	ADD_DEFINITIONS(-DVANGERS_SCRIPTING)
	ADD_SUBDIRECTORY("script")
ENDIF()

ADD_LIBRARY(vangers_settings STATIC
	settings/gamepad_mapping.cpp
	settings/input_binding.cpp
	settings/legacy_settings_import.cpp
	settings/settings.cpp
	settings/settings_io.cpp
	settings/text_encoding.cpp
)

TARGET_INCLUDE_DIRECTORIES(vangers_settings PUBLIC
	"${PROJECT_SOURCE_DIR}/src"
)

TARGET_LINK_LIBRARIES(vangers_settings PRIVATE
	SDL3::SDL3
	toml11::toml11
)

IF(NOT MSVC)
	TARGET_COMPILE_OPTIONS(vangers_settings PRIVATE -fno-finite-math-only)
ENDIF()

SET(vangers_SRCS
	3d/3d_math.cpp
	3d/3dgraph.cpp
	3d/3dobject.cpp
	3d/dynamics.cpp
	3d/optimize.cpp
	actint/aci_scr.cpp
	actint/actint.cpp
	actint/actintml.cpp
	actint/ascr_fnc.cpp
	actint/chtree.cpp
	backg.cpp
	dast/poly3d.cpp
	iscreen/controls.cpp
	iscreen/hfont.cpp
	iscreen/i_chat.cpp
	iscreen/iextern.cpp
	iscreen/ikeys.cpp
	iscreen/imap_fnc.cpp
	iscreen/iml.cpp
	iscreen/iscr_fnc.cpp
	iscreen/iscreen.cpp
	iscreen/ivmap.cpp
	iscreen/settings_adapter.cpp
	iscreen/smooth.cpp
	legacy/legacy_dispatchers.cpp
	legacy/legacy_network_state.cpp
	legacy/legacy_state.cpp
	network.cpp
	network_cancel.cpp
	network_object.cpp
	network_object_store.cpp
	network_object_world.cpp
	network_game_settings.cpp
	network_game_mode_runtime.cpp
	network_mod_manifest.cpp
	palette.cpp
	particle/bmp2scr.cpp
	particle/deform.cpp
	particle/df.cpp
	particle/light.cpp
	particle/particle.cpp
	particle/partmap.cpp
	particle/pmaptype.cpp
	rle.cpp
	road.cpp
	sound/music.cpp
	sound/sound.cpp
	#sqint/sqibody.cpp #FOR surmap
	#sqint/sqicore.cpp #FOR surmap
	terra/compress.cpp
	terra/huff1.cpp
	terra/land.cpp
	terra/perpslop.cpp
	terra/siderend.cpp #ASM
	terra/slopskip.cpp
	terra/splay.cpp
	terra/vmap.cpp #ASM
	ui/acs_content.cpp
	ui/acs_source_screens.cpp
	ui/actint_bitmap_source.cpp
	ui/actint_button_source.cpp
	ui/actint_counter_source.cpp
	ui/actint_indicator_source.cpp
	ui/actint_item_source.cpp
	ui/actint_location_source.cpp
	ui/actint_matrix_source.cpp
	ui/actint_menu_draw.cpp
	ui/actint_menu_source.cpp
	ui/actint_panel_draw.cpp
	ui/actint_panel_source.cpp
	ui/actint_prm_source.cpp
	ui/actint_surface_source.cpp
	ui/actint_widget_draw.cpp
	ui/actint_world_source.cpp
	ui/embedded_source.cpp
	ui/iscreen_draw.cpp
	ui/iscreen_source.cpp
	ui/layout_source.cpp
	ui/ml_source.cpp
	ui/screen_capture.cpp
	ui/ui_content.cpp
	ui/ui_renderer.cpp
	ui/ui_test.cpp
	units/effect.cpp
	units/hobj.cpp
	units/live_intents.cpp
	units/items.cpp
	units/mechos.cpp
	units/moveland.cpp
	units/sensor.cpp
	units/track.cpp
	uvs/diagen.cpp
	uvs/screen.cpp
	uvs/univang.cpp
	xgamepad.cpp
	xsocket.cpp
	zmod_client.cpp
	${WINDOWS_RES}
        actint/layout.h)

IF(VANGERS_SCRIPTING)
	LIST(APPEND vangers_SRCS
		units/scripted_world_object.cpp
		uvs/live_bridge.cpp
		uvs/live_commands.cpp
		uvs/live_content.cpp
		uvs/live_inventory.cpp
		uvs/live_orders.cpp
		uvs/live_trade.cpp
	)
ENDIF()

if (ANDROID)
	ADD_LIBRARY(vangers STATIC ${vangers_SRCS}
		$<TARGET_OBJECTS:xtool>
		$<TARGET_OBJECTS:xgraph>
		$<TARGET_OBJECTS:xsound>
	)
else()
	ADD_EXECUTABLE(vangers ${vangers_SRCS})

	IF(WIN32)
		SET(WIN_LIB
			wsock32
			#-mwindows
			#-Wl,-subsystem,windows
		)
	ENDIF(WIN32)

endif(ANDROID)

function(CONFIGURE_VANGERS_TARGET target_name)
	TARGET_LINK_LIBRARIES(${target_name} PRIVATE
		vangers_core
		vangers_settings
		SDL3::SDL3
		SDL3_net::SDL3_net
		Clunk::Clunk
		${OGG_LIBRARY}
		${VORBIS_LIBRARY}
		${VORBISFILE_LIBRARY}
		${FFMPEG_LIBRARIES}
		${ZLIB_LIBRARIES}
		${OPENGL_LIBRARIES}
		${WIN_LIB}
		${STEAM_LIBS}
	)

	IF(VANGERS_SCRIPTING)
		TARGET_LINK_LIBRARIES(${target_name} PRIVATE vangers_script)
	ENDIF()

	if (NOT ANDROID)
		TARGET_LINK_LIBRARIES(${target_name} PRIVATE
			xtool
			xgraph
			xsound
		)
	endif()
endfunction()

CONFIGURE_VANGERS_TARGET(vangers)

TARGET_LINK_LIBRARIES(vangers PRIVATE toml11::toml11)

# Keep a PDB next to the executable so the in-game crash handler can resolve
# its stack trace through dbghelp. GNU ld 2.4x supports emitting PDB directly.
if (MINGW)
	TARGET_LINK_OPTIONS(vangers PRIVATE
		"-Wl,--pdb=${CMAKE_CURRENT_BINARY_DIR}/vangers.pdb"
	)
endif()

# Development-only legacy content importer. It links the same sources as the
# game plus the retained text parser and native graph loaders; the runtime
# target never links this executable.
if (NOT ANDROID AND NOT EMSCRIPTEN)
	ADD_EXECUTABLE(vangers_ui_content_ir EXCLUDE_FROM_ALL
		${vangers_SRCS}
		ui/native_actint_loader.cpp
		ui/native_actint_screens.cpp
		ui/native_screen_loader.cpp
		ui/native_ui_stream.cpp
		ui/ui_content_ir.cpp
	)
	TARGET_COMPILE_DEFINITIONS(vangers_ui_content_ir PRIVATE VANGERS_UI_CONTENT_IR)
	CONFIGURE_VANGERS_TARGET(vangers_ui_content_ir)
endif()
