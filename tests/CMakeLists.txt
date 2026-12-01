add_executable(VaporwaveTests
    TestMain.cpp
    TestSupport.cpp
    QueueTests.cpp
    UserDataTests.cpp
    LibraryTests.cpp
    TextLyricsTests.cpp
    TagReaderTests.cpp
)
vw_apply_project_options(VaporwaveTests)
target_link_libraries(VaporwaveTests PRIVATE VaporwaveCore)
set_target_properties(VaporwaveTests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

foreach(suite IN ITEMS queue userdata library text-lyrics tags)
    add_test(NAME "core.${suite}" COMMAND VaporwaveTests "${suite}")
    set_tests_properties("core.${suite}" PROPERTIES TIMEOUT 30 LABELS core)
endforeach()
