# Stable upstream sources are unmodified. LAME is an encoder-only, replaceable DLL.
add_subdirectory("${PROJECT_SOURCE_DIR}/third_party/export" "${PROJECT_BINARY_DIR}/lame")
# Unlike MSVC, clang only accepts vector intrinsics in files compiled for that instruction set. LAME
# still chooses at run time, so only the matching routines get the flag.
if(CMAKE_C_COMPILER_ID STREQUAL "Clang")
  set(VW_LAME_SIMD "${PROJECT_SOURCE_DIR}/third_party/lame-4.1/libmp3lame/vector")
  set_source_files_properties(
    "${VW_LAME_SIMD}/avx2_choose_table.c" "${VW_LAME_SIMD}/avx2_quantize_lines.c" TARGET_DIRECTORY
    vw_lame PROPERTIES COMPILE_OPTIONS "-mavx2")
  set_source_files_properties("${VW_LAME_SIMD}/avx512_quantize_lines.c" TARGET_DIRECTORY vw_lame
                              PROPERTIES COMPILE_OPTIONS "-mavx512f")
  # the run-time processor check comes from clang's own support library
  execute_process(
    COMMAND "${CMAKE_C_COMPILER}" /clang:-print-resource-dir
    OUTPUT_VARIABLE VW_CLANG_RESOURCES
    OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
  target_link_libraries(vw_lame
                        PRIVATE "${VW_CLANG_RESOURCES}/lib/windows/clang_rt.builtins-x86_64.lib")
endif()
block()
set(BUILD_TESTING OFF)
set(BUILD_PROGRAMS OFF)
set(BUILD_EXAMPLES OFF)
set(BUILD_DOCS OFF)
set(BUILD_CXXLIBS OFF)
set(INSTALL_MANPAGES OFF)
set(BUILD_SHARED_LIBS OFF)
set(WITH_OGG OFF)
add_subdirectory("${PROJECT_SOURCE_DIR}/third_party/flac-1.5.0" "${PROJECT_BINARY_DIR}/flac"
                 EXCLUDE_FROM_ALL)
endblock()
target_compile_options(FLAC PRIVATE /W0)
