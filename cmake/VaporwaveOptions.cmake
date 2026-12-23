# Compiler and linker settings shared by every first-party target.
#
# Policy: every warning is an error. Nothing is switched off here; a warning is fixed at its cause
# in the code. Third-party headers are included as "external" (see VaporwaveThirdParty.cmake), which
# is how MSVC separates code we own from code we vendor.

include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/VaporwaveReleaseChecks.cmake")
vw_require_optimized_release()

if(CMAKE_BUILD_TYPE STREQUAL "Release")
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
  add_custom_target(
    vw_verify_release_optimization ALL
    COMMAND "${CMAKE_COMMAND}" "-DVW_COMPILE_COMMANDS=${CMAKE_BINARY_DIR}/compile_commands.json" -P
            "${CMAKE_CURRENT_LIST_DIR}/VaporwaveReleaseChecks.cmake"
    COMMENT "Checking Release compiler optimization"
    VERBATIM)
endif()

# The C runtime is linked statically so the app runs without the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Program databases in every configuration, so crashes in release builds can be symbolised.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "ProgramDatabase")

# Release builds use link-time code generation (/GL + /LTCG), as the previous MSBuild project did.
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

# Apply the common C++ language, diagnostics, security and linker policy to a first-party target.
function(vw_apply_project_options target)
  if(TARGET vw_verify_release_optimization)
    add_dependencies(${target} vw_verify_release_optimization)
  endif()
  # C++20: C++/WinRT then uses the standard <coroutine> instead of MSVC's retired
  # <experimental/coroutine>.
  target_compile_features(${target} PRIVATE cxx_std_20)
  set_target_properties(
    ${target}
    PROPERTIES CXX_STANDARD 20
               CXX_STANDARD_REQUIRED ON
               CXX_EXTENSIONS OFF)

  target_compile_options(
    ${target}
    PRIVATE /W4 # all warnings that matter for production code
            /WX # ...and each of them stops the build
            /permissive- # standard conformance
            /Zc:__cplusplus # report the real language version in __cplusplus
            /Zc:inline # drop unreferenced COMDATs
            /utf-8 # sources and execution character set are UTF-8
            /EHsc # standard C++ exception handling
            /sdl # extra security checks; also makes the deprecated unsafe CRT calls errors
            /guard:cf # Control Flow Guard
            /bigobj # nlohmann/json produces large object files
  )

  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE NOMINMAX)

  target_link_options(
    ${target}
    PRIVATE
    /WX # linker warnings stop the build too
    /guard:cf
    /DEBUG # write the .pdb
    $<$<CONFIG:Release>:/OPT:REF>
    $<$<CONFIG:Release>:/OPT:ICF>
    $<$<CONFIG:Release>:/INCREMENTAL:NO>)
  if(NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "ARM64")
    target_link_options(${target} PRIVATE /CETCOMPAT)
  endif()
endfunction()
