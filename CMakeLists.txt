cmake_minimum_required(VERSION 3.15)

# GDExtensions must use the release CRT (/MD) on all configurations so that all
# linked libraries agree on a single runtime — godot-cpp enforces this too.
cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL" CACHE STRING "" FORCE)

project(godot-ajantv2 VERSION 1.0.1 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(CMAKE_GENERATOR_PLATFORM MATCHES "arm64|aarch64|ARM64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64|ARM64")
    set(ARCH "arm64")
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(ARCH "x86_64")
else()
    set(ARCH "x86_32")
endif()

# godot-cpp
set(GODOTCPP_DEFAULT_API_VERSION "4.4")
add_subdirectory("${PROJECT_SOURCE_DIR}/lib/godot-cpp")

# libyuv
add_subdirectory("${PROJECT_SOURCE_DIR}/lib/libyuv" EXCLUDE_FROM_ALL)

# CMake >= 4.0 sets CMAKE_OSX_SYSROOT to "" by default, which breaks libajantv2's
# CMakeOptions.cmake (requires a full SDK path to parse the version). Fix: aja-video/libajantv2#60
if(APPLE AND NOT CMAKE_OSX_SYSROOT)
    execute_process(
        COMMAND xcrun --sdk macosx --show-sdk-path
        OUTPUT_VARIABLE CMAKE_OSX_SYSROOT
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    set(CMAKE_OSX_SYSROOT "${CMAKE_OSX_SYSROOT}" CACHE STRING "macOS SDK path" FORCE)
endif()

# libajantv2 (disable everything we don't need)
set(AJANTV2_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(AJANTV2_DISABLE_DRIVER ON CACHE BOOL "" FORCE)
set(AJANTV2_DISABLE_TESTS ON CACHE BOOL "" FORCE)
set(AJANTV2_DISABLE_TOOLS ON CACHE BOOL "" FORCE)
set(AJANTV2_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(AJANTV2_DISABLE_PLUGIN_LOAD ON CACHE BOOL "" FORCE)
set(LIBAJANTV2_DIR "${PROJECT_SOURCE_DIR}/lib/libajantv2")
add_subdirectory("${PROJECT_SOURCE_DIR}/lib/libajantv2" EXCLUDE_FROM_ALL)

if(MSVC AND TARGET ajantv2)
    foreach(_defs_property IN ITEMS COMPILE_DEFINITIONS INTERFACE_COMPILE_DEFINITIONS)
        get_target_property(_ajantv2_defs ajantv2 ${_defs_property})
        if(_ajantv2_defs)
            list(REMOVE_ITEM _ajantv2_defs AJA_DEBUG _DEBUG -DAJA_DEBUG -D_DEBUG)
            set_target_properties(ajantv2 PROPERTIES ${_defs_property} "${_ajantv2_defs}")
        endif()
    endforeach()
    target_compile_options(ajantv2 PRIVATE /UAJA_DEBUG /U_DEBUG)
endif()

file(GLOB_RECURSE INCLUDES CONFIGURE_DEPENDS "src/*.hpp")
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp")

add_library(GodotAJANTV2 SHARED ${SOURCES} ${INCLUDES})

if(MSVC)
    target_compile_options(GodotAJANTV2 PRIVATE /UAJA_DEBUG /U_DEBUG)
endif()

set_target_properties(GodotAJANTV2 PROPERTIES
    PREFIX "lib"
    OUTPUT_NAME "godot-ajantv2.$<IF:$<PLATFORM_ID:Windows>,windows,$<IF:$<PLATFORM_ID:Darwin>,macos,linux>>.$<IF:$<CONFIG:Debug>,debug,release>.${ARCH}"
)

target_include_directories(GodotAJANTV2 PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/lib/libyuv/include"
    "${PROJECT_SOURCE_DIR}/lib/libajantv2"
    "${PROJECT_SOURCE_DIR}/lib/libajantv2/ajantv2/includes"
    "${PROJECT_SOURCE_DIR}/lib/libajantv2/ajabase"
    "${PROJECT_SOURCE_DIR}/lib/libajantv2/ajaanc/includes"
)

target_link_libraries(GodotAJANTV2 PRIVATE godot::cpp yuv ajantv2)

set_target_properties(GodotAJANTV2 PROPERTIES
    SKIP_RPATH TRUE
    BUILD_RPATH_USE_ORIGIN TRUE
    SKIP_BUILD_RPATH FALSE
    BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH_USE_LINK_PATH FALSE)
if(APPLE)
    set_target_properties(GodotAJANTV2 PROPERTIES INSTALL_RPATH "@loader_path")
elseif(UNIX)
    set_target_properties(GodotAJANTV2 PROPERTIES INSTALL_RPATH "$ORIGIN")
endif()

install(TARGETS GodotAJANTV2
    RUNTIME DESTINATION "${PROJECT_SOURCE_DIR}/demo/addons/godot-ajantv2/bin"
    LIBRARY DESTINATION "${PROJECT_SOURCE_DIR}/demo/addons/godot-ajantv2/bin"
)
