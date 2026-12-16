cmake_minimum_required(VERSION 3.16)
project(VsLop VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(VSLOP_BUILD_TIER 1 CACHE STRING "OS Compatibility Tier (1=Modern/XP+, 2=Retro, 3=Classic)")

# 1. Core + SQLite embarquÃ©
add_library(vslop_core STATIC
    third_party/sqlite/sqlite3.c
    core/codec_registry.cpp
    core/wrapped_db.cpp
)
target_include_directories(vslop_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite
)
target_compile_definitions(vslop_core PUBLIC VSLOP_TIER=${VSLOP_BUILD_TIER})
if(UNIX AND NOT APPLE)
    target_link_libraries(vslop_core PUBLIC dl pthread)
endif()

# 2. DÃ©pendances Tier 1 : wxWidgets 3.2 + libvlc 3.0
if(WIN32)
    find_package(wxWidgets CONFIG REQUIRED)
    set(VSLOP_WX_LIBS wx::core wx::base)
    set(VLC_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/vlc_sdk" CACHE PATH "Chemin vers le SDK VLC")
    set(LIBVLC_INCLUDE_DIRS "${VLC_SDK_DIR}/include")
    set(LIBVLC_LIBRARIES "${VLC_SDK_DIR}/lib/libvlc.lib")
else()
    find_package(wxWidgets REQUIRED COMPONENTS core base)
    include(${wxWidgets_USE_FILE})
    set(VSLOP_WX_LIBS ${wxWidgets_LIBRARIES})
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(LIBVLC REQUIRED libvlc)
    if(UNIX AND NOT APPLE)
        pkg_check_modules(GTK3 REQUIRED gtk+-3.0)
    endif()
endif()

# 3. ExÃ©cutable VsLop (Tier 1)
add_executable(VsLop WIN32 MACOSX_BUNDLE
    backends/libvlc_tier1/vlc_backend.cpp
    ui/wx_tier1/main.cpp
)

target_include_directories(VsLop PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/backends/libvlc_tier1
    ${LIBVLC_INCLUDE_DIRS}
    ${GTK3_INCLUDE_DIRS}
)

target_link_libraries(VsLop PRIVATE
    vslop_core
    ${VSLOP_WX_LIBS}
    ${LIBVLC_LIBRARIES}
    ${GTK3_LIBRARIES}
)

if(MSVC)
    target_compile_options(vslop_core PRIVATE /utf-8)
    target_compile_options(VsLop PRIVATE /utf-8)
    target_compile_definitions(vslop_core PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(VsLop PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()