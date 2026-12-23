# Vaporwave for Windows: the custom-renderer app (Direct3D 11 + Direct2D + DirectWrite).
#
# Build:   powershell -ExecutionPolicy Bypass -File build.ps1 [-Config Release|Debug] Output:
# build/<config>/Vaporwave.exe, with its fonts in build/<config>/assets/
#
# Targets VaporwaveCore   the UI-free core in src/ (audio engine, decoder, tags, library, user data,
# playback, SMTC, taskbar) Vaporwave       the app in app/ (window, renderer, widget kit, pages)
# framerec        build/<config>/tools/framerec.exe, the screen-change recorder used by
# tools/perf/perf.ps1 VaporwaveTests  core regression tests, registered with CTest when
# BUILD_TESTING is enabled

cmake_minimum_required(VERSION 3.28...4.5)
project(
  Vaporwave
  VERSION 1.0.0
  DESCRIPTION "Vaporwave music player for Windows"
  LANGUAGES C CXX RC)

if(NOT MSVC)
  message(
    FATAL_ERROR
      "Vaporwave is built with the MSVC compiler (Visual Studio 2026 Build Tools). Use build.ps1.")
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # compile_commands.json, read by clang-tidy

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(VaporwaveOptions)
include(VaporwaveThirdParty)
include(VaporwaveExportCodecs)

# ----------------------------------------
# Core
# ----------------------------------------
file(GLOB_RECURSE VW_CORE_SOURCES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/*.cpp"
     "${PROJECT_SOURCE_DIR}/src/*.h")
add_library(VaporwaveCore STATIC ${VW_CORE_SOURCES})
vw_apply_project_options(VaporwaveCore)
target_include_directories(VaporwaveCore PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_include_directories(VaporwaveCore SYSTEM PRIVATE
  "${PROJECT_SOURCE_DIR}/third_party/taglib-2.3.2/taglib/mpeg/id3v2"
  "${PROJECT_SOURCE_DIR}/third_party/taglib-2.3.2/taglib/mpeg/id3v1")
target_link_libraries(
  VaporwaveCore
  PUBLIC vw_third_party
         user32
         ole32
         shell32
         uuid
         mfplat
         mf
         mfreadwrite
         mfuuid
         propsys
         shlwapi
         winmm
         windowsapp
         xmllite
  PRIVATE vw_stb_vorbis tag bcrypt vw_lame FLAC)

# ----------------------------------------
# App
# ----------------------------------------
file(GLOB_RECURSE VW_APP_SOURCES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/app/*.cpp"
     "${PROJECT_SOURCE_DIR}/app/*.h")
list(FILTER VW_APP_SOURCES EXCLUDE REGEX "[/\\\\]main\\.cpp$")
add_library(VaporwaveUi STATIC ${VW_APP_SOURCES})
vw_apply_project_options(VaporwaveUi)
target_include_directories(VaporwaveUi PUBLIC "${PROJECT_SOURCE_DIR}/app")
target_link_libraries(VaporwaveUi PUBLIC VaporwaveCore user32 gdi32 dxguid comdlg32 comctl32)

add_executable(
  Vaporwave WIN32 "${PROJECT_SOURCE_DIR}/app/main.cpp" "${PROJECT_SOURCE_DIR}/app/app.rc"
                  "${PROJECT_SOURCE_DIR}/app/app.manifest")
file(GLOB_RECURSE VW_LANGUAGE_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/assets/lang/*.json")
# Recompile embedded resources whenever the icon or a license text or a language file changes.
set_property(SOURCE "${PROJECT_SOURCE_DIR}/app/app.rc" APPEND PROPERTY
             OBJECT_DEPENDS "${PROJECT_SOURCE_DIR}/assets/vaporwave.ico"
                            "${PROJECT_SOURCE_DIR}/assets/vaporwave-light.ico"
                            "${PROJECT_SOURCE_DIR}/LICENSE"
                            "${PROJECT_SOURCE_DIR}/assets/licenses/taglib-NOTICE.txt"
                            "${PROJECT_SOURCE_DIR}/assets/licenses/lame-NOTICE.txt"
                            "${PROJECT_SOURCE_DIR}/assets/licenses/flac-NOTICE.txt"
                            "${PROJECT_SOURCE_DIR}/assets/licenses/disclaimer.txt"
                            "${PROJECT_SOURCE_DIR}/assets/licenses/miniaudio-LICENSE.txt"
                            "${PROJECT_SOURCE_DIR}/assets/licenses/alex-brush-OFL.txt"
                            "${PROJECT_SOURCE_DIR}/assets/licenses/material-icons-LICENSE.txt"
                            "${PROJECT_SOURCE_DIR}/assets/licenses/vaporwave-icons-NOTICE.txt"
                            "${PROJECT_SOURCE_DIR}/third_party/json/LICENSE.MIT"
                            "${PROJECT_SOURCE_DIR}/third_party/signalsmith-stretch/LICENSE.txt"
                            "${PROJECT_SOURCE_DIR}/third_party/signalsmith-linear/LICENSE.txt"
                            "${PROJECT_SOURCE_DIR}/third_party/stb/LICENSE"
                            "${PROJECT_SOURCE_DIR}/app/lang.rc"
                            ${VW_LANGUAGE_FILES})
vw_apply_project_options(Vaporwave)
target_include_directories(Vaporwave PRIVATE "${PROJECT_SOURCE_DIR}/app")
target_link_libraries(Vaporwave PRIVATE VaporwaveUi)
set_target_properties(Vaporwave PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

# The fonts are loaded from <exe folder>/assets at run time.
set(VW_RUNTIME_ASSETS "${PROJECT_SOURCE_DIR}/assets/vw_icons.ttf"
                      "${PROJECT_SOURCE_DIR}/assets/alex_brush.ttf")
add_custom_command(
  TARGET Vaporwave
  POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:Vaporwave>/assets"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${VW_RUNTIME_ASSETS}
          "$<TARGET_FILE_DIR:Vaporwave>/assets"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PROJECT_SOURCE_DIR}/LICENSE"
          "$<TARGET_FILE_DIR:Vaporwave>/LICENSE"
  COMMENT "Copying fonts next to Vaporwave.exe"
  VERBATIM)

# MPL-covered library source accompanies the executable, including its original notices
# and bundled UTF8-CPP source. Vaporwave's own code remains BSD-3-Clause.
add_custom_command(TARGET Vaporwave POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:Vaporwave>/licenses"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${PROJECT_SOURCE_DIR}/third_party/taglib-2.3.2.tar.gz"
    "${PROJECT_SOURCE_DIR}/assets/licenses/taglib-NOTICE.txt"
    "$<TARGET_FILE_DIR:Vaporwave>/licenses"
  VERBATIM)

# ----------------------------------------
# Tools
# ----------------------------------------
add_custom_command(TARGET Vaporwave POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:Vaporwave>/licenses/lame-build"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${PROJECT_SOURCE_DIR}/third_party/lame-4.1.tar.gz"
    "${PROJECT_SOURCE_DIR}/third_party/flac-1.5.0.tar.xz"
    "${PROJECT_SOURCE_DIR}/assets/licenses/lame-NOTICE.txt"
    "${PROJECT_SOURCE_DIR}/assets/licenses/lame-BUILD.txt"
    "${PROJECT_SOURCE_DIR}/assets/licenses/LGPL-2.1.txt"
    "${PROJECT_SOURCE_DIR}/assets/licenses/flac-NOTICE.txt"
    "$<TARGET_FILE_DIR:Vaporwave>/licenses"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${PROJECT_SOURCE_DIR}/third_party/lame-4.1/COPYING"
    "$<TARGET_FILE_DIR:Vaporwave>/licenses/lame-COPYING.txt"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${PROJECT_SOURCE_DIR}/third_party/lame-4.1/LICENSE"
    "$<TARGET_FILE_DIR:Vaporwave>/licenses/lame-LICENSE.txt"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${PROJECT_SOURCE_DIR}/third_party/export/CMakeLists.txt"
    "$<TARGET_FILE_DIR:Vaporwave>/licenses/lame-build/CMakeLists.txt"
  VERBATIM)
add_executable(framerec "${PROJECT_SOURCE_DIR}/tools/perf/framerec.cpp")
vw_apply_project_options(framerec)
target_include_directories(framerec PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(framerec PRIVATE user32 d3d11 windowsapp)
set_target_properties(framerec PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tools")

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
