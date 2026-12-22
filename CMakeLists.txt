cmake_minimum_required(VERSION 3.27) # ftdi_utils >= 1.6 exports $<COMPILE_ONLY:...>

project(e384commlib
    VERSION 0.52.0
    LANGUAGES CXX
)

include(CMakePackageConfigHelpers)
include(GNUInstallDirs)

option(BUILD_FOR_LABVIEW "Build the library as a DLL wrapper for LabVIEW" OFF)
option(E384COMMLIB_BUILD_TESTS "Build the test executables (run them with ctest)" OFF)
option(E384COMMLIB_BUILD_BENCHMARKS "Build the filter benchmark (bench_filters, run it in Release)" OFF)
option(E384FILTERS_ENABLE_AVX2 "Compile the AVX2+FMA kernel of e384filters (used only if the CPU supports it)" ON)

# Shared filters module: coefficients designed by Iir1 + multichannel kernel.
# Linked by e384commlib and installed as e384commlib::e384filters, so that applications run exactly the same filters.

cmake_path(SET IIR1_PATH_CMAKE "$ENV{IIR1_PATH}")
list(APPEND CMAKE_PREFIX_PATH "${IIR1_PATH_CMAKE}")

find_package(iir 1.11 REQUIRED CONFIG) # Use the target iir::iir_static (iir_LIBRARIES is the shared library)

set(E384FILTERS_SOURCES
    include/e384filters/e384filters.h
    src/e384filters/e384filters_internal.h
    src/e384filters/e384filters_design.cpp
    src/e384filters/e384filters_multichannel.cpp
)

if(E384FILTERS_ENABLE_AVX2)
    # Only the kernel is compiled for AVX2: the rest stays baseline x64 and the kernel is selected at run time
    list(APPEND E384FILTERS_SOURCES src/e384filters/e384filters_kernel_avx2.cpp)
    if(MSVC)
        set_source_files_properties(src/e384filters/e384filters_kernel_avx2.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
    else()
        set_source_files_properties(src/e384filters/e384filters_kernel_avx2.cpp PROPERTIES COMPILE_OPTIONS "-mavx2;-mfma")
    endif()
endif()

add_library(e384filters STATIC ${E384FILTERS_SOURCES})
add_library(e384commlib::e384filters ALIAS e384filters)

set_target_properties(e384filters PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    DEBUG_POSTFIX d
)

target_include_directories(e384filters
    PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(E384FILTERS_ENABLE_AVX2)
    target_compile_definitions(e384filters PRIVATE E384FILTERS_HAS_AVX2)
endif()

# PUBLIC: applications that link e384filters can also use Iir1 directly
target_link_libraries(e384filters PUBLIC iir::iir_static)

# Library

set(LIB_SOURCES
    src/commandcoder.cpp
    src/framemanager.cpp
    src/messagedispatcher.cpp
    src/devices/emcropalkellydevice.cpp
    src/devices/emcrudbdevice.cpp
    src/devices/emcrftdidevice.cpp
    src/devices/emcr192blm_el03c_mb02_mez03_fw_v01.cpp
    src/devices/emcr192blm_el03c_mb02_mez03_fw_v02.cpp
    src/devices/emcr192blm_el03c_mb02_mez03_fw_v03.cpp
    src/devices/emcr192blm_el03c_mb02_mez03_fw_v04.cpp
    src/devices/emcr192blm_el03c_mb02_mez03_fw_v05.cpp
    src/devices/emcr192blm_el03c_mb03_mez04_fw_v01.cpp
    src/devices/emcr192blm_el03c_mb03_mez04_fw_v02.cpp
    src/devices/emcr192blm_el03c_mb03_mez04_fw_v03.cpp
    src/devices/emcr192blm_el03c_mb03_mez04_fw_v04.cpp
    src/devices/emcr192blm_el03c_mb03_mez04_fw_v05.cpp
    src/devices/emcr192blm_el03c_mb03_mez04_fw_v06.cpp
    src/devices/emcr192blm_el03c_mb03_mez04_fw_v08.cpp
    src/devices/emcr192blm_el03c_mb03_mez04_fw_v09.cpp
    src/devices/emcr192blm_el03c_mb03_mez06_fw_v07.cpp
    src/devices/emcr192blm_el03c_mb03_mez06_fw_v09.cpp
    src/devices/emcr192blm_el03c_mb03_mez06_fw_v10.cpp
    src/devices/emcr192blm_el08b_mb03_mez06_fw_v09.cpp
    src/devices/emcr192blm_el08b_mb02_mez03_fw_v09.cpp
    src/devices/emcr8blm_el03c_digbrd_fw_v01.cpp
    src/devices/emcr8blm_el08b_digbrd_fw_v01.cpp
    src/devices/emcr384nanopores.cpp
    src/devices/emcr384nanopores_sr7p5khz_v01.cpp
    src/devices/emcr384patchclamp_prot_v01_fw_v02.cpp
    src/devices/emcr384patchclamp_prot_v04_fw_v03.cpp
    src/devices/emcr384patchclamp_prot_v04_fw_v04.cpp
    src/devices/emcr384patchclamp_prot_v04_fw_v05.cpp
    src/devices/emcr384patchclamp_prot_v05_fw_v06.cpp
    src/devices/emcr384patchclamp_el07cd_prot_v06_fw_v01.cpp
    src/devices/emcr384patchclamp_el07cd_prot_v06_fw_v02.cpp
    src/devices/emcr384patchclamp_el07c_prot_v07_fw_v03.cpp
    src/devices/emcr384patchclamp_el07c_prot_v08_fw_v04.cpp
    src/devices/emcr384patchclamp_el07e_fw_v04.cpp
    src/devices/emcr384patchclamp_el07e_fw_v05.cpp
    src/devices/emcr384patchclamp_el07e_fw_v06.cpp
    src/devices/emcr384patchclamp_el07e_fw_v07.cpp
    src/devices/emcr16patchclamp_el07e_digbrd_fw_v01.cpp
    src/devices/emcr384voltageclamp_prot_v04_fw_v03.cpp
    src/devices/emcr10mhz.cpp
    src/devices/emcr10mhzsb.cpp
    src/devices/emcr2x10mhz.cpp
    src/devices/emcr2x10mhz_fet.cpp
    src/devices/emcr2x10mhz_sb_pcbv02_festim.cpp
    src/devices/emcr4x10mhz.cpp
    src/devices/emcr4x10mhz_sb_pcbv02_festim_ch12_v01.cpp
    src/devices/emcr24x10mhz_only8ch.cpp
    src/devices/emcr24x10mhz_el05c12_pcbv01.cpp
    src/devices/emcr24x10mhz_el05c34_pcbv01.cpp
    src/devices/emcr24x10mhz_el05c1_pcbv02.cpp
    src/devices/emcr24x10mhz_el05c2_pcbv02.cpp
    src/devices/emcr24x10mhz_el05c3_pcbv02.cpp
    src/devices/emcr24x10mhz_el05c4_pcbv02.cpp
    src/devices/emcr24x10mhz_el05c1_pcbv02_fwv05.cpp
    src/devices/emcr24x10mhz_el05c2_pcbv02_fwv05.cpp
    src/devices/emcr24x10mhz_el05c3_pcbv02_fwv05.cpp
    src/devices/emcr24x10mhz_el05c4_pcbv02_fwv05.cpp
    src/devices/emcr32x10mhz_el05c2_pcbv01.cpp
    src/devices/emcrtestboardel07ab.cpp
    src/devices/emcrtestboardel07cd.cpp
    src/devices/emcrqc01atb_v01.cpp
    src/devices/emcrqc01atb_pcbv02.cpp
    src/devices/emcrtestboardel05c5_v01.cpp
    src/devices/emcr8patchclamp_el07cd_artix7.cpp
    src/devices/emcr8patchclamp_el07e_artix7_pcbv03_fw_v01.cpp
    src/devices/emcr8npatchclamp_el07c_artix7_pcbv01.cpp
    src/devices/emcr8npatchclamp_el07e_artix7_pcbv02.cpp
    src/devices/emcr8npatchclamp_el07e_artix7_pcbv02_fw_v02.cpp
    src/devices/emcrsuperduck_pcbv01.cpp
    src/devices/emcrftdilibloadtestfake.cpp
    src/devices/emcrcyusblibloadtestfake.cpp
    src/devices/emcroklibloadtestfake.cpp
    src/devices/emcr384nanoporesfake.cpp
    src/devices/emcr384patchclampfake.cpp
    src/devices/emcr10mhzfake.cpp
    src/devices/emcr2x10mhzfake.cpp
    src/devices/emcr4x10mhzfake.cpp
    src/devices/emcrtestboardel07cdfake.cpp
    src/model/boardmodel.cpp
    src/model/channelmodel.cpp
    src/calibration/tomlcalibrationmanager.cpp
    src/calibration/csvcalibrationmanager.cpp
    src/peripherals/okinfo.cpp
    src/peripherals/okprogrammer.cpp
    src/peripherals/udbprogrammer.cpp
    src/peripherals/udbutils.cpp
    src/peripherals/libraryloader.cpp
    src/peripherals/cyusbwrapper.cpp
    src/peripherals/okfrontpanelwrapper.cpp
)

if(BUILD_FOR_LABVIEW)
    set(TARGET_NAME "e384commlib_labview")

    list(APPEND LIB_SOURCES src/e384commlib_labview.cpp)
    set(LIB_HEADERS include/e384commlib_labview.h)

    add_library(${TARGET_NAME} SHARED ${LIB_SOURCES} ${LIB_HEADERS})
    add_library(e384commlib::e384commlib ALIAS ${TARGET_NAME})

    target_compile_definitions(${TARGET_NAME} PRIVATE
        E384COMMLIB_LIBRARY
    )

    target_compile_definitions(${TARGET_NAME} PUBLIC
        E384COMMLIB_LABVIEW_WRAPPER
    )

    cmake_path(SET LABVIEW_TO_C_PATH_CMAKE "$ENV{LABVIEW_TO_C_PATH}")
	include(${LABVIEW_TO_C_PATH_CMAKE}cmake/Findlabview2c.cmake)

	target_link_libraries(${TARGET_NAME}
		PUBLIC
		labview2c::labview2c
	)

else()
    set(TARGET_NAME "e384commlib")

    add_library(${TARGET_NAME} STATIC ${LIB_SOURCES})
    add_library(e384commlib::e384commlib ALIAS ${TARGET_NAME})

    target_compile_definitions(${TARGET_NAME} PUBLIC E384COMMLIB_STATIC)

endif()

# C standard

set_target_properties(${TARGET_NAME} PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

# Include directories

target_include_directories(${TARGET_NAME}
    PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/calibration>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/devices>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/model>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/peripherals>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# Defines

target_compile_definitions(${TARGET_NAME}
    PUBLIC
    COMMLIB_MAJOR=${PROJECT_VERSION_MAJOR}
    COMMLIB_MINOR=${PROJECT_VERSION_MINOR}
    COMMLIB_PATCH=${PROJECT_VERSION_PATCH}
)

# Transitive dependency

cmake_path(SET FRONT_PANEL_PATH_CMAKE "$ENV{FRONT_PANEL_PATH}")
include(${FRONT_PANEL_PATH_CMAKE}/cmake/FindFrontPanel.cmake)

cmake_path(SET TOML_PP_PATH_CMAKE "$ENV{TOML_PP_PATH}")
include(${TOML_PP_PATH_CMAKE}/cmake/Findtomlpp.cmake)

cmake_path(SET FTDI_UTILS_PATH_CMAKE "$ENV{FTDI_UTILS_PATH}")
list(APPEND CMAKE_PREFIX_PATH "${FTDI_UTILS_PATH_CMAKE}")

find_package(ftdi_utils 1.10.0 REQUIRED CONFIG)

target_link_libraries(${TARGET_NAME}
    PUBLIC
    FrontPanel::FrontPanel
    tomlpp::tomlpp
    ftdi_utils::ftdi_utils
    e384filters
)

# CyAPI (Cypress FX3 SDK) is no longer linked: the UDB devices use e384_cyusb.dll, loaded at
# runtime (src/peripherals/cyusbwrapper.cpp). The Windows libraries are used by
# src/peripherals/libraryloader.cpp, shared by the wrappers of the vendor DLLs: cfgmgr32 to check
# whether a device is plugged in before loading a DLL, shell32/ole32/uuid to find the Program Files folder.
target_link_libraries(${TARGET_NAME}
    PRIVATE
    $<$<PLATFORM_ID:Windows>:cfgmgr32 shell32 ole32 uuid>
)

# FrontPanel (okFrontPanel.dll) is delay-loaded with MSVC: Windows does not load it when the program
# starts, e384commLib loads it only when an Opal Kelly device is used (src/peripherals/okfrontpanelwrapper.cpp).
# PUBLIC: /DELAYLOAD is an option of the final link, so it must reach the executable or DLL that links
# e384commLib (EMCR.exe, e384commlib_labview.dll), also through the installed package.
# The import library (okFrontPanel.lib) stays linked through FrontPanel::FrontPanel above.
target_link_options(${TARGET_NAME}
    PUBLIC
    $<$<CXX_COMPILER_ID:MSVC>:/DELAYLOAD:okFrontPanel.dll>
)
target_link_libraries(${TARGET_NAME}
    PUBLIC
    $<$<CXX_COMPILER_ID:MSVC>:delayimp>
)

# target name debug/release

set_target_properties(${TARGET_NAME} PROPERTIES
    DEBUG_POSTFIX d
)

# Tests

if(E384COMMLIB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Benchmarks

if(E384COMMLIB_BUILD_BENCHMARKS)
    add_executable(bench_filters benchmarks/bench_filters.cpp)
    target_link_libraries(bench_filters PRIVATE e384filters)
    set_target_properties(bench_filters PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
endif()

# Install

cmake_path(SET E384COMMLIB_PATH_CMAKE "$ENV{E384COMMLIB_PATH}")
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX ${E384COMMLIB_PATH_CMAKE} CACHE PATH "Install path" FORCE)
endif()

install(TARGETS ${TARGET_NAME} e384filters
    EXPORT e384commlibTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Install header

install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    FILES_MATCHING
    PATTERN "*.h"
    PATTERN "*.hpp"
)

# Export target

install(EXPORT e384commlibTargets
    FILE e384commlibTargets.cmake
    NAMESPACE e384commlib::
    DESTINATION "${CMAKE_INSTALL_PREFIX}/cmake"
)

# Config package

configure_package_config_file(
    cmake/e384commlibConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/e384commlibConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_PREFIX}/cmake
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/e384commlibConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/e384commlibConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/e384commlibConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_PREFIX}/cmake
)
