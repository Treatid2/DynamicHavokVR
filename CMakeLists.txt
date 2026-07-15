cmake_minimum_required(VERSION 3.24)

project(DynamicHavokVR VERSION 0.1.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "DynamicHavokVR targets Skyrim VR and must be built on Windows.")
endif()

set(SKSEVR_ROOT "" CACHE PATH "Path to the SKSEVR source root containing skse64/ and skse64_common/")
set(OPENVR_ROOT "" CACHE PATH "Path to the OpenVR SDK root containing headers/openvr.h")

if(SKSEVR_ROOT STREQUAL "")
    message(FATAL_ERROR "Set SKSEVR_ROOT to the SKSEVR source root, for example: -DSKSEVR_ROOT=K:/Mark/VS/extern/sksevr_2_00_12/src/sksevr")
endif()

if(OPENVR_ROOT STREQUAL "")
    message(FATAL_ERROR "Set OPENVR_ROOT to the OpenVR SDK root, for example: -DOPENVR_ROOT=K:/Mark/VS/extern/openvr")
endif()

if(NOT EXISTS "${SKSEVR_ROOT}/skse64/PluginAPI.h")
    message(FATAL_ERROR "SKSEVR_ROOT does not contain skse64/PluginAPI.h: ${SKSEVR_ROOT}")
endif()

if(NOT EXISTS "${SKSEVR_ROOT}/skse64_common/skse_version.h")
    message(FATAL_ERROR "SKSEVR_ROOT does not contain skse64_common/skse_version.h: ${SKSEVR_ROOT}")
endif()

if(NOT EXISTS "${OPENVR_ROOT}/headers/openvr.h")
    message(FATAL_ERROR "OPENVR_ROOT does not contain headers/openvr.h: ${OPENVR_ROOT}")
endif()

add_library(DynamicHavokVR SHARED
    DynamicHavokVR/Configuration.cpp
    DynamicHavokVR/HavokSettings.cpp
    DynamicHavokVR/Logger.cpp
    DynamicHavokVR/main.cpp
    DynamicHavokVR/OpenVRClient.cpp
    DynamicHavokVR/RefreshMonitor.cpp
)

target_compile_features(DynamicHavokVR PRIVATE cxx_std_23)

target_compile_definitions(DynamicHavokVR
    PRIVATE
        DYNAMICHAVOKVR_EXPORTS
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _WINDOWS
        _USRDLL
)

target_include_directories(DynamicHavokVR
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/DynamicHavokVR"
        "${SKSEVR_ROOT}"
        "${OPENVR_ROOT}/headers"
)

target_precompile_headers(DynamicHavokVR PRIVATE DynamicHavokVR/pch.h)

if(MSVC)
    target_compile_options(DynamicHavokVR PRIVATE /W4 /MP /permissive-)
    set_property(TARGET DynamicHavokVR PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
else()
    message(WARNING "This project is intended for MSVC. Other compilers are untested.")
endif()

set(DYNAMIC_HAVOK_PACKAGE_DIR "${CMAKE_BINARY_DIR}/Data/SKSE/Plugins")

set_target_properties(DynamicHavokVR PROPERTIES
    OUTPUT_NAME DynamicHavokVR
    RUNTIME_OUTPUT_DIRECTORY "${DYNAMIC_HAVOK_PACKAGE_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${DYNAMIC_HAVOK_PACKAGE_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
)

foreach(CONFIG IN ITEMS Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${CONFIG}" CONFIG_UPPER)
    set_target_properties(DynamicHavokVR PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${CONFIG_UPPER} "${DYNAMIC_HAVOK_PACKAGE_DIR}"
        LIBRARY_OUTPUT_DIRECTORY_${CONFIG_UPPER} "${DYNAMIC_HAVOK_PACKAGE_DIR}"
        ARCHIVE_OUTPUT_DIRECTORY_${CONFIG_UPPER} "${CMAKE_BINARY_DIR}/lib/${CONFIG}"
    )
endforeach()

add_custom_command(TARGET DynamicHavokVR POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:DynamicHavokVR>"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/DynamicHavokVR/DynamicHavokVR.ini"
        "$<TARGET_FILE_DIR:DynamicHavokVR>/DynamicHavokVR.ini"
    COMMENT "Copying DynamicHavokVR.ini to package output"
)

install(TARGETS DynamicHavokVR RUNTIME DESTINATION Data/SKSE/Plugins)
install(FILES DynamicHavokVR/DynamicHavokVR.ini DESTINATION Data/SKSE/Plugins)
