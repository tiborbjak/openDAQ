set(MODULE_NAME empty_module)
set(TEST_APP test_${MODULE_NAME})

set(TEST_SOURCES test_empty_module.cpp
                 test_app.cpp
)

add_executable(${TEST_APP} ${TEST_SOURCES}
)

target_link_libraries(${TEST_APP} PRIVATE ${OPENDAQ_SDK_TARGET_NAMESPACE}::opendaq_test_utils gtest
                                          ${OPENDAQ_SDK_TARGET_NAMESPACE}::${MODULE_NAME}
)

# Exists only when the module is built together with openDAQ and its tests.
if (TARGET test_logger)
    opendaq_target_pch_reuse(${TEST_APP} test_logger)
endif()

add_test(NAME ${TEST_APP}
         COMMAND $<TARGET_FILE_NAME:${TEST_APP}>
         WORKING_DIRECTORY $<TARGET_FILE_DIR:${TEST_APP}>
)

if (COMMAND setup_target_for_coverage AND OPENDAQ_ENABLE_COVERAGE)
    setup_target_for_coverage(${TEST_APP}coverage ${TEST_APP} ${TEST_APP}coverage)
endif()
