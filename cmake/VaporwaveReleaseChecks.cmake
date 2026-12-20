# Check both cached defaults and generated commands: /GL alone does not optimize code.
include_guard(GLOBAL)

function(vw_check_release_flags label flags)
  separate_arguments(options WINDOWS_COMMAND "${flags}")
  set(optimization "missing")
  foreach(option IN LISTS options)
    if(option MATCHES "^[-/]O([012dx])$")
      set(optimization "${CMAKE_MATCH_1}")
    endif()
  endforeach()
  if(NOT optimization STREQUAL "2")
    message(FATAL_ERROR
      "Unoptimized Release build refused (${label}): expected effective /O2, found ${optimization}. "
      "Load tools/VsEnv.ps1 and configure with cmake --fresh --preset release. "
      "Do not reuse a cache from failed compiler detection.")
  endif()
endfunction()

function(vw_require_optimized_release)
  if(CMAKE_BUILD_TYPE STREQUAL "Release")
    foreach(language IN ITEMS C CXX)
      vw_check_release_flags("${language} Release flags"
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
  math(EXPR last "${count} - 1")
  set(checked 0)
  foreach(index RANGE ${last})
    string(JSON source GET "${commands}" ${index} file)
    string(TOLOWER "${source}" lower_source)
    if(NOT lower_source MATCHES "\\.(c|cc|cpp|cxx|ixx)$")
      continue() # Resource compilation has no code optimizer.
    endif()
    string(JSON command GET "${commands}" ${index} command)
    vw_check_release_flags("${source}" "$ENV{CL} ${command} $ENV{_CL_}")
    math(EXPR checked "${checked} + 1")
  endforeach()
  if(checked EQUAL 0)
    message(FATAL_ERROR "No C/C++ Release compiler commands were checked.")
  endif()
  message(STATUS "Verified /O2 in all ${checked} C/C++ Release compiler commands")
endif()
