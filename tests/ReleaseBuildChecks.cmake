file(MAKE_DIRECTORY "${WORK}")
set(driver "${WORK}/flags.cmake")
file(WRITE "${driver}"
  "include(\"${ROOT}/cmake/VaporwaveReleaseChecks.cmake\")\n"
  "vw_check_release_flags(\"regression fixture\" \"\${FLAGS}\")\n")

function(check_flags flags expected)
  execute_process(COMMAND "${CMAKE_COMMAND}" "-DFLAGS=${flags}" -P "${driver}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
  if(expected AND NOT result EQUAL 0)
    message(FATAL_ERROR "Optimized flags rejected: ${flags}\n${output}${error}")
  elseif(NOT expected AND result EQUAL 0)
    message(FATAL_ERROR "Unsafe Release flags accepted: ${flags}")
  endif()
endfunction()

check_flags("" FALSE)
check_flags("/GL /Zi" FALSE)
check_flags("/O2 /Od" FALSE)
check_flags("/O1" FALSE)
check_flags("/O2 /Ob2 /DNDEBUG /GL" TRUE)
check_flags("/Od -O2 /Zi" TRUE)

# Reproduce the recovered-compiler/empty-cache failure, including just one bad language.
file(WRITE "${WORK}/cache.cmake"
  "include(\"${ROOT}/cmake/VaporwaveReleaseChecks.cmake\")\n"
  "set(CMAKE_BUILD_TYPE Release)\n"
  "set(CMAKE_C_FLAGS_RELEASE /O2)\n"
  "set(CMAKE_CXX_FLAGS_RELEASE \"\")\n"
  "vw_require_optimized_release()\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -P "${WORK}/cache.cmake"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(result EQUAL 0 OR NOT error MATCHES "Unoptimized Release build refused")
  message(FATAL_ERROR "Empty cached C++ Release flags were not rejected: ${output}${error}")
endif()

file(WRITE "${WORK}/commands.json"
  "[{\"file\":\"audio.cpp\",\"command\":\"cl /O2 /GL /Od /c audio.cpp\"}]")
execute_process(COMMAND "${CMAKE_COMMAND}"
  "-DVW_COMPILE_COMMANDS=${WORK}/commands.json"
  -P "${ROOT}/cmake/VaporwaveReleaseChecks.cmake"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(result EQUAL 0 OR NOT error MATCHES "Unoptimized Release build refused")
  message(FATAL_ERROR "A source optimization override was not rejected: ${output}${error}")
endif()
file(WRITE "${WORK}/commands.json"
  "[{\"file\":\"app.rc\",\"command\":\"rc /nologo app.rc\"},"
  "{\"file\":\"audio.cpp\",\"command\":\"cl /O2 /GL /c audio.cpp\"}]")
execute_process(COMMAND "${CMAKE_COMMAND}"
  "-DVW_COMPILE_COMMANDS=${WORK}/commands.json"
  -P "${ROOT}/cmake/VaporwaveReleaseChecks.cmake"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "Valid C++ and resource commands rejected: ${output}${error}")
endif()
message(STATUS "Release optimization guards passed")
