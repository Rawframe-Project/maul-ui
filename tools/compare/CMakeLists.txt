# Maul UI against its rivals, on the same work: built and run on demand by
# tools/compare/run.sh, never by CI (timings are no gate). Each rival is
# fetched at a fixed commit, so a run measures the same code until this
# file changes.

cmake_minimum_required(VERSION 3.25)
project(maul_ui_compare LANGUAGES C CXX)

set(CMAKE_C_STANDARD 23)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)

# Maul UI from this checkout, Release, as it ships, without its tests.
set(MAUL_UI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MAUL_UI_BUILD_BENCH OFF CACHE BOOL "" FORCE)
set(MAUL_UI_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
set(MAUL_UI_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../.. maul-ui)

# The rivals. SOURCE_SUBDIR names no directory, so that FetchContent only
# downloads them; each is built below as the comparison needs it.
FetchContent_Declare(yoga
    GIT_REPOSITORY https://github.com/facebook/yoga.git
    GIT_TAG 8e31207cf5d5e6bd9ec06b55a5a5b2d492dde2d9 # v3.2.2
    SOURCE_SUBDIR none)
FetchContent_Declare(clay
    GIT_REPOSITORY https://github.com/nicbarker/clay.git
    GIT_TAG b25a31c1a152915cd7dd6796e6592273e5a10aac # v0.14
    SOURCE_SUBDIR none)
FetchContent_MakeAvailable(yoga clay)

# Yoga's core library with its own CMake file and flags (C++20, -O2).
add_subdirectory(${yoga_SOURCE_DIR}/yoga yoga EXCLUDE_FROM_ALL)

# The shared driver, and the layout harness with Clay's single header
# compiled into it.
add_library(compare_driver STATIC compare.c)
target_include_directories(compare_driver PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(compare_layout compare_layout.c)
target_include_directories(compare_layout PRIVATE ${clay_SOURCE_DIR})
target_link_libraries(compare_layout PRIVATE compare_driver maul-ui yogacore m)
set_target_properties(compare_layout PROPERTIES LINKER_LANGUAGE CXX)
