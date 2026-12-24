# Vendored third-party code (third_party/). It is kept byte-for-byte as published upstream so it can
# be updated by replacing the files; it is therefore not held to the project's warning rules.
#
# vw_third_party   header-only libraries (miniaudio, nlohmann/json, stb, Signalsmith Stretch /
# Linear). Included as SYSTEM, which CMake turns into MSVC's /external:I with /external:W0.
# Diagnostics inside these headers are not reported, while our own code that includes them is still
# compiled at /W4 /WX. vw_stb_vorbis    the Ogg Vorbis decoder, the one vendored file that is a
# compiled source rather than a header. It and TagLib are built with compiler warnings off (/w).

include_guard(GLOBAL)

# Stable upstream release, unchanged. Used under MPL-1.1 (see the packaged notice). Keep its
# optional tools/tests out of the application build.
block()
set(BUILD_TESTING OFF)
set(BUILD_BINDINGS OFF)
set(BUILD_EXAMPLES OFF)
set(BUILD_SHARED_LIBS OFF)
set(ENABLE_STATIC_RUNTIME ON)
set(WITH_ZLIB OFF)
set(WITH_APE OFF)
set(WITH_ASF OFF)
set(WITH_DSF OFF)
set(WITH_MATROSKA OFF)
set(WITH_MOD OFF)
set(WITH_SHORTEN OFF)
set(WITH_TRUEAUDIO OFF)
add_subdirectory("${PROJECT_SOURCE_DIR}/third_party/taglib-2.3.2" "${PROJECT_BINARY_DIR}/taglib"
                 EXCLUDE_FROM_ALL)
endblock()
# TagLib's own build file turns on -Wall, which clang-cl reads as every warning there is.
target_compile_options(tag PRIVATE /w)
target_include_directories(
  tag SYSTEM
  INTERFACE "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/third_party/taglib-2.3.2/taglib>"
            "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/third_party/taglib-2.3.2/taglib/toolkit>"
            "$<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/taglib>"
            "$<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/taglib/taglib>")

set(VW_THIRD_PARTY_DIR "${PROJECT_SOURCE_DIR}/third_party")

add_library(vw_third_party INTERFACE)
target_include_directories(
  vw_third_party SYSTEM
  INTERFACE "${VW_THIRD_PARTY_DIR}" "${VW_THIRD_PARTY_DIR}/miniaudio" "${VW_THIRD_PARTY_DIR}/stb"
            "${VW_THIRD_PARTY_DIR}/signalsmith-stretch"
            "${VW_THIRD_PARTY_DIR}/signalsmith-linear/include")
# miniaudio's configuration changes its structures, so every file that includes miniaudio.h must see
# the same set.
target_compile_definitions(vw_third_party INTERFACE MA_NO_ENCODING MA_NO_GENERATION MA_NO_ENGINE
                                                    MA_NO_NODE_GRAPH MA_NO_RESOURCE_MANAGER)

add_library(vw_stb_vorbis STATIC "${VW_THIRD_PARTY_DIR}/stb/stb_vorbis.c")
set_target_properties(vw_stb_vorbis PROPERTIES LINKER_LANGUAGE C)
target_compile_options(vw_stb_vorbis PRIVATE /utf-8 /guard:cf /w)

# stb distributes its declarations and implementation together. Expose an unchanged copy with a
# header suffix for consumers of STB_VORBIS_HEADER_ONLY; the C target still compiles the upstream
# source directly.
configure_file("${VW_THIRD_PARTY_DIR}/stb/stb_vorbis.c"
               "${PROJECT_BINARY_DIR}/generated/stb_vorbis.h" COPYONLY)
target_include_directories(vw_stb_vorbis SYSTEM PUBLIC "${PROJECT_BINARY_DIR}/generated")
