# Vaporwave build integration, BSD-3-Clause. Upstream LAME source is unmodified.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(VaporwaveLame LANGUAGES C)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
set(LAME_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lame-4.1" CACHE PATH "LAME 4.1 source")
file(GLOB VW_LAME_SOURCES "${LAME_SOURCE_DIR}/libmp3lame/*.c")
list(FILTER VW_LAME_SOURCES EXCLUDE REGEX "mpglib_interface\\.c$")
# The x86 vector routines (SSE2, AVX2, AVX-512). LAME picks among them at run time from the
# processor's feature bits, so one DLL serves every CPU. The Arm (NEON) file is left out.
file(GLOB VW_LAME_VECTOR "${LAME_SOURCE_DIR}/libmp3lame/vector/*.c")
list(FILTER VW_LAME_VECTOR EXCLUDE REGEX "neon_[^/]*\\.c$")
add_library(vw_lame SHARED ${VW_LAME_SOURCES} ${VW_LAME_VECTOR})
target_include_directories(vw_lame SYSTEM PUBLIC "${LAME_SOURCE_DIR}/include")
target_include_directories(vw_lame PRIVATE "${LAME_SOURCE_DIR}" "${LAME_SOURCE_DIR}/libmp3lame")
target_compile_options(vw_lame PRIVATE /W0 "/FI${LAME_SOURCE_DIR}/configMS.h" /guard:cf)
target_link_options(vw_lame PRIVATE /guard:cf /DYNAMICBASE /NXCOMPAT)
target_compile_definitions(vw_lame PRIVATE _CRT_SECURE_NO_WARNINGS)
set_target_properties(vw_lame PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON OUTPUT_NAME mp3lame
  INTERPROCEDURAL_OPTIMIZATION_RELEASE OFF
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
