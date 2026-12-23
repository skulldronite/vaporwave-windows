# Check both cached defaults and generated commands: /GL alone does not optimize code.
include_guard(GLOBAL)

# Stop configuring unless the last /O option in `flags` is /O2.
function(vw_check_release_flags label flags)
  separate_arguments(options WINDOWS_COMMAND "${flags}")
  set(optimization "missing")
  foreach(option IN LISTS options)
    if(option MATCHES "^[-/]O([012dx])$")
      set(optimization "${CMAKE_MATCH_1}")
    endif()
  endforeach()
  if(NOT optimization STREQUAL "2")
    message(
      FATAL_ERROR
        "Unoptimized Release build refused (${label}): expected effective /O2, "
        "found ${optimization}. "
        "Load tools/VsEnv.ps1 and configure with cmake --fresh --preset release. "
        "Do not reuse a cache from failed compiler detection.")
  endif()
endfunction()

# Check the cached and environment flags of a Release configuration.
function(vw_require_optimized_release)
  if(CMAKE_BUILD_TYPE STREQUAL "Release")
    foreach(language IN ITEMS C CXX)
      vw_check_release_flags(
        "${language} Release flags"
        "$ENV{CL} ${CMAKE_${language}_FLAGS} ${CMAKE_${language}_FLAGS_RELEASE} $ENV{_CL_}")
    endforeach()
  endif()
endfunction()

# Script mode is also run before compilation to catch target/source overrides.
if(DEFINED VW_COMPILE_COMMANDS)
  file(READ "${VW_COMPILE_COMMANDS}" commands)
  string(JSON count LENGTH "${commands}")
  if(count EQUAL 0)
    message(FATAL_ERROR "Release compiler command database is empty.")
  endif()
  set(_checked 0)
  set(_next 0)
  while(_next LESS count)
    set(_index ${_next})
    math(EXPR _next "${_next} + 1") # before any continue()
    string(JSON source GET "${commands}" ${_index} file)
    string(TOLOWER "${source}" lower_source)
    if(NOT lower_source MATCHES "\\.(c|cc|cpp|cxx|ixx)$")
      continue() # Resource compilation has no code optimizer.
    endif()
    string(JSON command GET "${commands}" ${_index} command)
    vw_check_release_flags("${source}" "$ENV{CL} ${command} $ENV{_CL_}")
    math(EXPR _checked "${_checked} + 1")
  endwhile()
  if(_checked EQUAL 0)
    message(FATAL_ERROR "No C/C++ Release compiler commands were checked.")
  endif()
  message(STATUS "Verified /O2 in all ${_checked} C/C++ Release compiler commands")
endif()
