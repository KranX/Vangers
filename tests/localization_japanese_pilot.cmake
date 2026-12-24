INCLUDE("${CMAKE_CURRENT_LIST_DIR}/locale_fixture.cmake")
STRING(RANDOM LENGTH 12 ALPHABET 0123456789abcdef nonce)
SET(stage "${TEST_ROOT}/pilot-${nonce}")
SET(source "${stage}/source")
stage_diagen("${source}" "${DATA_ROOT}/data" en ja)
# A matching archive alone would also pass if a missing line was packed in English.
EXECUTE_PROCESS(COMMAND "${SOURCE_PARSER}" pack ja WORKING_DIRECTORY "${source}"
 RESULT_VARIABLE result ERROR_VARIABLE stderr)
IF(NOT result STREQUAL "0" OR stderr MATCHES "missing Diagen source")
 MESSAGE(FATAL_ERROR "Japanese dialogue is incomplete: ${result}: ${stderr}")
ENDIF()
EXECUTE_PROCESS(COMMAND "${CMAKE_COMMAND}" -E compare_files
 "${source}/diagen_new.text" "${DATA_ROOT}/locales/ja/diagen.text" RESULT_VARIABLE result)
IF(NOT result STREQUAL "0")
 MESSAGE(FATAL_ERROR "Packaged Japanese dialogue is stale")
ENDIF()

# Match an installed game: the executable and locale payload are separate
# from the original game data, with no explicit locale-root override. Include
# characters that cannot round-trip through the usual Windows code pages.
SET(bin "${stage}/bin-日本語-Ж")
FILE(MAKE_DIRECTORY "${bin}" "${stage}/game data")
install_probe("${RUNTIME_PARSER}" "${bin}")
FILE(COPY "${DATA_ROOT}/locales/en" "${DATA_ROOT}/locales/ja" DESTINATION "${bin}/locales")
FILE(COPY "${DATA_ROOT}/diagen_eng.text" DESTINATION "${stage}/game data")
GET_FILENAME_COMPONENT(exe "${RUNTIME_PARSER}" NAME)
EXECUTE_PROCESS(COMMAND "${CMAKE_COMMAND}" -E env --unset=VANGERS_LOCALES
 "${bin}/${exe}" japanese-pilot
 WORKING_DIRECTORY "${stage}/game data" RESULT_VARIABLE result OUTPUT_VARIABLE stdout ERROR_VARIABLE stderr)
IF(NOT result STREQUAL "0")
 MESSAGE(FATAL_ERROR "Japanese runtime regression: ${stdout}\n${stderr}")
ENDIF()
FILE(REMOVE_RECURSE "${stage}")
