# Builds test code without optimization, unless OPENDAQ_OPTIMIZE_TESTS is ON.
#
# Most of the time spent compiling tests in an optimized build goes into the optimizer.
# The libraries and modules under test keep the optimization level of the build type.
# Not applied with MSVC, where /Od conflicts with the /O2 and /Ob2 of the build type.

# opendaq_target_test_optimization(<target>)
# For test executables and the mocks they use. Does nothing without tests, when the mocks are only built to be installed.
function(opendaq_target_test_optimization TARGET_NAME)
    if (MSVC OR OPENDAQ_OPTIMIZE_TESTS OR NOT OPENDAQ_ENABLE_TESTS)
        return()
    endif()

    target_compile_options(${TARGET_NAME} PRIVATE $<$<NOT:$<CONFIG:Debug>>:-O0>)
endfunction()

# opendaq_directory_test_optimization(<dir>)
# Applies opendaq_target_test_optimization() to every executable named test_* in a directory and its subdirectories,
# so that test runners which share a PCH also share the optimization level the PCH requires.
function(opendaq_directory_test_optimization DIR)
    get_property(TARGETS DIRECTORY "${DIR}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach (TARGET_NAME IN LISTS TARGETS)
        get_target_property(TARGET_TYPE ${TARGET_NAME} TYPE)
        if (TARGET_TYPE STREQUAL "EXECUTABLE" AND TARGET_NAME MATCHES "^test_")
            opendaq_target_test_optimization(${TARGET_NAME})
        endif()
    endforeach()

    get_property(SUBDIRS DIRECTORY "${DIR}" PROPERTY SUBDIRECTORIES)
    foreach (SUBDIR IN LISTS SUBDIRS)
        opendaq_directory_test_optimization("${SUBDIR}")
    endforeach()
endfunction()
