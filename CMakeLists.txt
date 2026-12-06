cmake_minimum_required(VERSION 3.20)
project(Sapru LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Prefer a system SDL2; if it is not present, fetch the pinned upstream source.
find_package(SDL2 QUIET CONFIG)
if(TARGET SDL2::SDL2)
    set(SAPRU_SDL_TARGET SDL2::SDL2)
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(SDL2_PC QUIET IMPORTED_TARGET sdl2)
    endif()
    if(TARGET PkgConfig::SDL2_PC)
        set(SAPRU_SDL_TARGET PkgConfig::SDL2_PC)
    else()
        include(FetchContent)
        set(SDL_SHARED ON CACHE BOOL "" FORCE)
        set(SDL_STATIC OFF CACHE BOOL "" FORCE)
        set(SDL_TEST OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            SDL2
            GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
            GIT_TAG release-2.30.11
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(SDL2)
        if(TARGET SDL2::SDL2)
            set(SAPRU_SDL_TARGET SDL2::SDL2)
        elseif(TARGET SDL2)
            set(SAPRU_SDL_TARGET SDL2)
        else()
            message(FATAL_ERROR "SDL2 could not be configured. Install SDL2 development files and retry.")
        endif()
    endif()
endif()

find_package(OpenGL REQUIRED)

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
add_executable(sapru
    src/main.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(sapru PRIVATE ${IMGUI_DIR})
target_link_libraries(sapru PRIVATE ${SAPRU_SDL_TARGET} OpenGL::GL)

if(TARGET SDL2::SDL2main)
    target_link_libraries(sapru PRIVATE SDL2::SDL2main)
endif()

if(MSVC)
    target_compile_options(sapru PRIVATE /W4 /permissive-)
else()
    target_compile_options(sapru PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(APPLE)
    target_link_libraries(sapru PRIVATE "-framework Cocoa" "-framework IOKit" "-framework CoreVideo")
endif()
