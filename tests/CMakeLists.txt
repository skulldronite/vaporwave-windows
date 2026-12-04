add_executable(
  VaporwaveTests
  TestMain.cpp
  TestSupport.cpp
  QueueTests.cpp
  UserDataTests.cpp
  LibraryTests.cpp
  TextLyricsTests.cpp
  TagReaderTests.cpp
  MediaFixtures.cpp
  AudioPrimitiveTests.cpp
  AudioEngineTests.cpp
  LibraryScanTests.cpp
  ControllerTests.cpp
  ContainerTests.cpp
  CodecTests.cpp
  UiTests.cpp)
vw_apply_project_options(VaporwaveTests)
target_link_libraries(VaporwaveTests PRIVATE VaporwaveUi)
set_target_properties(VaporwaveTests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

foreach(
  suite IN
  ITEMS queue
        userdata
        library
        text-lyrics
        tags
        audio-primitives
        audio-engine
        scanning
        controller
        containers
        codecs)
  add_test(NAME "core.${suite}" COMMAND VaporwaveTests "${suite}")
  set_tests_properties("core.${suite}" PROPERTIES TIMEOUT 30 LABELS core)
endforeach()

add_test(NAME ui.regression COMMAND VaporwaveTests ui)
set_tests_properties(ui.regression PROPERTIES TIMEOUT 90 LABELS ui RUN_SERIAL TRUE)
add_custom_command(
  TARGET VaporwaveTests
  POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:VaporwaveTests>/assets"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${VW_RUNTIME_ASSETS}
          "$<TARGET_FILE_DIR:VaporwaveTests>/assets"
  COMMENT "Copying fonts next to VaporwaveTests.exe"
  VERBATIM)
