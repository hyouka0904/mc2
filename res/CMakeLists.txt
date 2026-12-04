set(RES_SOURCES libmain.cpp libmainc.cpp)

# Names of the game texts (IDS_*) for the resource library and the mod
# tools: string_names.inc from strings/strings.res.h, rewritten when it
# changes.
set(MC2_STRING_NAMES ${CMAKE_BINARY_DIR}/generated/string_names.inc)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/strings/strings.res.h)
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/strings/strings.res.h _mc2_ids REGEX "^[ \t]*IDS_[A-Za-z0-9_]+[ \t]*=")
set(_mc2_names "")
foreach(_line IN LISTS _mc2_ids)
	string(REGEX MATCH "IDS_[A-Za-z0-9_]+" _name "${_line}")
	string(APPEND _mc2_names "{\"${_name}\", ${_name}},\n")
endforeach()
file(CONFIGURE OUTPUT ${MC2_STRING_NAMES} CONTENT "${_mc2_names}" @ONLY)
add_library(mc2strings STATIC string_table.cpp)
set_target_properties(mc2strings PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON)
target_include_directories(mc2strings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/strings ${CMAKE_BINARY_DIR}/generated)

if("${CMAKE_SIZEOF_VOID_P}" EQUAL "8")
	message(STATUS "Target is 64 bits")
	set_property(GLOBAL PROPERTY FIND_LIBRARY_USE_LIB64_PATHS TRUE)
	set(res_suffix 64)
else("${CMAKE_SIZEOF_VOID_P}" EQUAL "8")
	message(STATUS "Target is 32 bits")
	set(res_suffix 32)
endif("${CMAKE_SIZEOF_VOID_P}" EQUAL "8")

include_directories("." "strings")
add_library(mc2res_${res_suffix} SHARED ${RES_SOURCES})
target_link_libraries(mc2res_${res_suffix} PRIVATE mc2strings)
