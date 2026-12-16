cmake_minimum_required(VERSION 3.16)
project(VsLop VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(VSLOP_BUILD_TIER 1 CACHE STRING "OS Compatibility Tier (1=Modern/XP+, 2=Retro, 3=Classic)")
option(VSLOP_WINXP "Build 32-bit Windows XP SP3 compatible binary using YY-Thunks" OFF)

if(WIN32 AND VSLOP_WINXP)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# 1. Core + SQLite
add_library(vslop_core STATIC
    third_party/sqlite/sqlite3.c
    core/codec_registry.cpp
    core/wrapped_db.cpp
    core/playlist.cpp
    core/updater.cpp
    core/stream_resolver.cpp
)
target_include_directories(vslop_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite
)
target_compile_definitions(vslop_core PUBLIC VSLOP_TIER=${VSLOP_BUILD_TIER})
if(WIN32)
    target_link_libraries(vslop_core PUBLIC winhttp)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(vslop_core PUBLIC dl pthread)
endif()

# 2. Tier 1 dependencies: wxWidgets 3.2 + libvlc 3.0
if(WIN32)
    find_package(wxWidgets CONFIG REQUIRED)
    set(VSLOP_WX_LIBS wx::core wx::base)
    if(VSLOP_WINXP)
        set(VLC_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/vlc_sdk_x86" CACHE PATH "Path to 32-bit VLC SDK")
    else()
        set(VLC_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/vlc_sdk" CACHE PATH "Path to VLC SDK")
    endif()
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

# 3. VsLop executable (Tier 1)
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

if(WIN32 AND VSLOP_WINXP)
    set(YY_THUNKS_OBJ "${CMAKE_CURRENT_SOURCE_DIR}/third_party/yy_thunks/objs/x86/YY_Thunks_for_WinXP.obj"
        CACHE FILEPATH "Path to YY_Thunks_for_WinXP.obj")
    if(NOT EXISTS "${YY_THUNKS_OBJ}")
        message(FATAL_ERROR "YY_Thunks_for_WinXP.obj not found at: ${YY_THUNKS_OBJ}")
    endif()
    target_link_libraries(VsLop PRIVATE "${YY_THUNKS_OBJ}" delayimp.lib)
    target_link_options(VsLop PRIVATE "/SUBSYSTEM:WINDOWS,5.01" "/DELAYLOAD:UxTheme.dll" "/DELAYLOAD:dwmapi.dll" "/DELAYLOAD:SHCore.dll")
endif()

if(MSVC)
    target_compile_options(vslop_core PRIVATE /utf-8)
    target_compile_options(VsLop PRIVATE /utf-8)
    target_compile_definitions(vslop_core PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(VsLop PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets")
    add_custom_command(TARGET VsLop POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:VsLop>/assets"
    )
endif()