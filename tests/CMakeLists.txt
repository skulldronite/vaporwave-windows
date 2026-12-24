add_executable(
  VaporwaveTests
  "${PROJECT_SOURCE_DIR}/app/app.rc"
  TestMain.cpp
  TestSupport.cpp
  QueueTests.cpp
  BackupTests.cpp
  UiTestSupport.cpp
  FieldSearchTests.cpp
  FieldPanelTests.cpp
  UserDataTests.cpp
  VisualizerPersistenceTests.cpp
  LibraryTests.cpp
  TextLyricsTests.cpp
  TagReaderTests.cpp
  TrackEditorTests.cpp
  MediaFixtures.cpp
  AudioPrimitiveTests.cpp
  AudioEngineTests.cpp
  AudioProtectionTests.cpp
  ProtectionAdvancedTests.cpp
  SettingsProtectionTests.cpp
  LibraryScanTests.cpp
  ControllerTests.cpp
  ContainerTests.cpp
  CodecTests.cpp
  AccentTests.cpp
  TempoTests.cpp
  ExportAudioTests.cpp
  BackgroundExportTests.cpp
  CoverCacheTests.cpp
  UiTests.cpp
  AppearanceTests.cpp
  WindowIconTests.cpp
  StoragePageTests.cpp
  PlayerControlTests.cpp
  InterfaceUpdateTests.cpp
  FieldTests.cpp
  FxMotionTests.cpp
  ControlAnimationTests.cpp
  InputDeviceTests.cpp
  PointerStateTests.cpp
  TextEntryTests.cpp
  PadInputTests.cpp
  VisualizerControlTests.cpp
  LyricMotionTests.cpp
  SpectrumDetailTests.cpp
  ArchivedNetworkSpectrum.cpp
  NetworkProfileTests.cpp
  SpectrumResponseTests.cpp
  I18nTests.cpp
  LanguageUiTests.cpp)
vw_apply_project_options(VaporwaveTests)
target_link_libraries(VaporwaveTests PRIVATE VaporwaveUi)

add_test(
  NAME build.release-optimization
  COMMAND
    "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/release-checks" -P
    "${CMAKE_CURRENT_SOURCE_DIR}/ReleaseBuildChecks.cmake")
target_compile_definitions(
  VaporwaveTests
  PRIVATE VW_TAGLIB_FIXTURES=L"${PROJECT_SOURCE_DIR}/third_party/taglib-2.3.2/tests/data")
set_target_properties(VaporwaveTests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

foreach(
  suite IN
  ITEMS protection-advanced
        audio-protection
        queue
        userdata
        library
        text-lyrics
        tags
        track-editor
        audio-primitives
        audio-engine
        scanning
        controller
        containers
        codecs
        covers
        accent
        tempo
        export-audio
        i18n
        spectrum-detail)
  add_test(NAME "core.${suite}" COMMAND VaporwaveTests "${suite}")
  set_tests_properties("core.${suite}" PROPERTIES TIMEOUT 30 LABELS core)
endforeach()

# These suites exercise multiple sample rates and independent oversampled references. Their workload
# is intentionally larger than a basic engine transport test.
set_tests_properties(core.audio-protection core.protection-advanced PROPERTIES TIMEOUT 90)

add_test(NAME ui.regression COMMAND VaporwaveTests ui)
set_tests_properties(ui.regression PROPERTIES TIMEOUT 90 LABELS ui RUN_SERIAL TRUE)
add_test(NAME ui.appearance COMMAND VaporwaveTests appearance)
set_tests_properties(ui.appearance PROPERTIES TIMEOUT 90 LABELS ui RUN_SERIAL TRUE)
add_test(NAME ui.storage-pages COMMAND VaporwaveTests storage-pages)
set_tests_properties(ui.storage-pages PROPERTIES TIMEOUT 90 LABELS ui RUN_SERIAL TRUE)
add_custom_command(
  TARGET VaporwaveTests
  POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:VaporwaveTests>/assets"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${VW_RUNTIME_ASSETS}
          "$<TARGET_FILE_DIR:VaporwaveTests>/assets"
  COMMENT "Copying fonts next to VaporwaveTests.exe"
  VERBATIM)

add_test(NAME ui.player-controls COMMAND VaporwaveTests player-controls)
add_test(NAME ui.input-devices COMMAND VaporwaveTests input-devices)
set_tests_properties(ui.input-devices PROPERTIES TIMEOUT 90 LABELS ui RUN_SERIAL TRUE)
set_tests_properties(ui.player-controls PROPERTIES TIMEOUT 90 LABELS ui RUN_SERIAL TRUE)

add_test(NAME ui.fields COMMAND VaporwaveTests fields)
set_tests_properties(ui.fields PROPERTIES TIMEOUT 90 LABELS ui RUN_SERIAL TRUE)
add_test(NAME ui.fx-motion COMMAND VaporwaveTests fx-motion)
set_tests_properties(ui.fx-motion PROPERTIES TIMEOUT 90 LABELS ui RUN_SERIAL TRUE)
add_test(NAME ui.lyric-motion COMMAND VaporwaveTests lyric-motion)
set_tests_properties(ui.lyric-motion PROPERTIES TIMEOUT 90 LABELS ui RUN_SERIAL TRUE)
add_test(NAME ui.spectrum-response COMMAND VaporwaveTests spectrum-response)
set_tests_properties(ui.spectrum-response PROPERTIES TIMEOUT 30 LABELS ui RUN_SERIAL TRUE)

add_test(NAME ui.language COMMAND VaporwaveTests language-ui)
set_tests_properties(ui.language PROPERTIES TIMEOUT 120 LABELS ui RUN_SERIAL TRUE)
