# e384commlib tests: plain executables run by CTest (no test framework)
# Enable with -DE384COMMLIB_BUILD_TESTS=ON, then run: ctest --test-dir <build dir> --output-on-failure

# Regression of the MessageDispatcher acquisition data path against the golden files in tests/golden.
# It needs access to the static library internals, so it is not built for the LabVIEW DLL.
if(NOT BUILD_FOR_LABVIEW)
    add_executable(md_regression md_regression.cpp test_common.h)
    target_link_libraries(md_regression PRIVATE ${TARGET_NAME})
    set_target_properties(md_regression PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
    add_test(NAME md_regression
        COMMAND md_regression check ${CMAKE_CURRENT_SOURCE_DIR}/golden
    )
endif()

# Shared filters module: design vs Iir1, kernels (AVX2 and scalar), bypass, continuity, decimation
add_executable(e384filters_tests e384filters_tests.cpp test_common.h)
target_link_libraries(e384filters_tests PRIVATE e384filters)
set_target_properties(e384filters_tests PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
add_test(NAME e384filters_tests COMMAND e384filters_tests)

# Interpretation of the Opal Kelly info sector (ELNF block, legacy six u16, userInfo).
# okinfo.cpp is compiled here and uses only the ftdi_utils decoder: no FrontPanel, no device,
# so it is built also for the LabVIEW DLL.
add_executable(okinfo_tests okinfo_tests.cpp test_common.h
    ${PROJECT_SOURCE_DIR}/src/peripherals/okinfo.cpp
)
target_include_directories(okinfo_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/peripherals)
target_link_libraries(okinfo_tests PRIVATE ftdi_utils::ftdi_utils)
set_target_properties(okinfo_tests PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
add_test(NAME okinfo_tests COMMAND okinfo_tests)
