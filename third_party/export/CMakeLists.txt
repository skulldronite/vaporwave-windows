# Vaporwave build integration, BSD-3-Clause. Upstream LAME source is unmodified.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(VaporwaveLame LANGUAGES C)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
set(LAME_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lame-3.100" CACHE PATH "LAME 3.100 source")
file(GLOB VW_LAME_SOURCES "${LAME_SOURCE_DIR}/libmp3lame/*.c")
list(FILTER VW_LAME_SOURCES EXCLUDE REGEX "mpglib_interface\\.c$")
add_library(vw_lame SHARED ${VW_LAME_SOURCES}
  "${LAME_SOURCE_DIR}/libmp3lame/vector/xmm_quantize_sub.c")
target_include_directories(vw_lame SYSTEM PUBLIC "${LAME_SOURCE_DIR}/include")
target_include_directories(vw_lame PRIVATE "${LAME_SOURCE_DIR}" "${LAME_SOURCE_DIR}/libmp3lame")
target_compile_options(vw_lame PRIVATE /W0 "/FI${LAME_SOURCE_DIR}/configMS.h" /guard:cf)
target_link_options(vw_lame PRIVATE /guard:cf)
target_compile_definitions(vw_lame PRIVATE _CRT_SECURE_NO_WARNINGS)
set_target_properties(vw_lame PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON OUTPUT_NAME mp3lame
  INTERPROCEDURAL_OPTIMIZATION_RELEASE OFF
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
