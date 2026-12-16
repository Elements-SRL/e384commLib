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
