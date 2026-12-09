cmake_minimum_required(VERSION 3.21)
project(GBEmulator LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BUILD_DESKTOP "Build the desktop application" ON)

# SDL3 + SDL3_ttf from submodules
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
add_subdirectory(external/SDL EXCLUDE_FROM_ALL)

set(SDLTTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(external/SDL_ttf EXCLUDE_FROM_ALL)

# Emulator core: every .cpp in src/
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/*.cpp")
list(FILTER CORE_SOURCES EXCLUDE REGEX "main.*\\.cpp")

add_library(GBCore STATIC ${CORE_SOURCES})
target_include_directories(GBCore PUBLIC "${PROJECT_SOURCE_DIR}/include_files")
target_link_libraries(GBCore PUBLIC SDL3::SDL3 SDL3_ttf::SDL3_ttf)

if(BUILD_DESKTOP)
    add_subdirectory(run_desktop)
endif()