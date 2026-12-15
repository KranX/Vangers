STRING(RANDOM LENGTH 12 ALPHABET 0123456789abcdef nonce)
SET(stage "${TEST_ROOT}/third-${nonce}")
FILE(MAKE_DIRECTORY "${stage}/data/zz-test")
FILE(GLOB common "${SOURCE_ROOT}/*.dil" "${SOURCE_ROOT}/room.lst")
FILE(COPY ${common} "${SOURCE_ROOT}/scenario" "${SOURCE_ROOT}/en" DESTINATION "${stage}/data")

# Translate only two strings, deliberately in reverse order. First use their
# original values: missing files AND missing individual keys must fall back to EN.
SET(source "${stage}/data/zz-test/Podish.query.toml")
FILE(STRINGS "${SOURCE_ROOT}/en/Podish.query.toml" fields REGEX "^\"(prefix|postfix)\"")
LIST(REVERSE fields)
LIST(JOIN fields "\n" fields)
FILE(WRITE "${source}" "[dialogue]\n${fields}\n")
FUNCTION(pack locale diagnostic)
 EXECUTE_PROCESS(COMMAND "${SOURCE_PARSER}" pack "${locale}"
  WORKING_DIRECTORY "${stage}" RESULT_VARIABLE result OUTPUT_VARIABLE stdout ERROR_VARIABLE stderr TIMEOUT 30)
 IF(diagnostic STREQUAL "")
  IF(NOT result STREQUAL "0" OR NOT stderr MATCHES "missing Diagen source.*Podish.query.toml")
   MESSAGE(FATAL_ERROR "Expected partial Diagen translation: ${result}: ${stdout}\n${stderr}")
  ENDIF()
 ELSEIF(result STREQUAL "0" OR NOT stderr MATCHES "${diagnostic}")
  MESSAGE(FATAL_ERROR "Expected rejection: ${diagnostic}: ${result}: ${stdout}\n${stderr}")
 ENDIF()
ENDFUNCTION()
pack(zz-test "")
EXECUTE_PROCESS(COMMAND "${CMAKE_COMMAND}" -E compare_files
 "${stage}/diagen_new.text" "${ENGLISH_ARCHIVE}" RESULT_VARIABLE different)
IF(different)
 MESSAGE(FATAL_ERROR "Translation order or fallback changed the English archive")
ENDIF()

# Quoted content must stay a single field, not be tokenized again as script.
FILE(WRITE "${source}" [=[[dialogue]
"topic.mechos.0" = 'THIRD LOCALE TEST "yes" {#topic.fostral} @?'
]=])
pack(zz-test "")
FILE(READ "${stage}/diagen_new.text" archive HEX)
STRING(HEX "THIRD LOCALE TEST \"yes\" {#topic.fostral} @?" marker)
STRING(FIND "${archive}" "${marker}00" found)
IF(found LESS 0)
 MESSAGE(FATAL_ERROR "The compiler ignored or re-parsed translated prose")
ENDIF()

FOREACH(invalid IN ITEMS "@? 2 6 0" "{#topic.mechos}" "[#topic.other]" "")
 FILE(WRITE "${source}" "[dialogue]\n\"topic.mechos.0\" = '${invalid}'\n")
 pack(zz-test "Invalid Diagen text.*topic.mechos.0")
ENDFOREACH()
FILE(WRITE "${source}" "[dialogue]\n\"topic.mechos.title\" = 'mechos:B'\n")
pack(zz-test "Invalid Diagen text.*topic.mechos.title")
FILE(WRITE "${source}" "[dialogue]\n\"topic.wrong\" = 'typo'\n")
pack(zz-test "Unused Diagen string.*topic.wrong")
FILE(WRITE "${source}" "[dialogue]\n\"prefix\" = '$(Cirt Delivery)'\n")
pack(zz-test "Diagen substitution mismatch.*prefix")
FILE(WRITE "${source}" "[dialogue]\n")
FILE(WRITE "${stage}/data/zz-test/Podish.text.toml" "[dialogue]\n\"good_cirt_delivery.1\" = 'missing variable'\n")
pack(zz-test "Diagen substitution mismatch.*good_cirt_delivery.1")

# Reference locales must never silently mix languages.
FILE(COPY "${SOURCE_ROOT}/ru" DESTINATION "${stage}/data")
FOREACH(locale ru en)
 FILE(WRITE "${stage}/data/${locale}/Podish.query.toml" "[dialogue]\n")
 pack("${locale}" "Missing or reused Diagen string.*prefix")
ENDFOREACH()
