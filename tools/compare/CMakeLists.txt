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

# The text comparison. Its fonts: Liberation Sans from the test fonts, and
# Noto Sans Arabic and Noto Sans JP from Google Fonts' repository at a
# fixed commit, checked by their hash.
set(font_dir ${CMAKE_CURRENT_BINARY_DIR}/fonts)
set(fonts https://raw.githubusercontent.com/google/fonts/5026800714d07231937d92eb4cceabf06e05d74e/ofl)
file(DOWNLOAD ${fonts}/notosansarabic/NotoSansArabic%5Bwdth,wght%5D.ttf
    ${font_dir}/NotoSansArabic.ttf
    EXPECTED_HASH SHA256=63111b5b2e074dd48cc67692e0a2726d86ee94c1c37fe8598257b7b4e87e869e)
file(DOWNLOAD ${fonts}/notosansjp/NotoSansJP%5Bwght%5D.ttf
    ${font_dir}/NotoSansJP.ttf
    EXPECTED_HASH SHA256=c2f3b4d463500a2ddcd3849cded1fceeb9fd6d1c32e6cbecd568453ba50fc68f)
file(COPY_FILE ${CMAKE_CURRENT_SOURCE_DIR}/../../test/fonts/LiberationSans-Regular.ttf
    ${font_dir}/LiberationSans-Regular.ttf ONLY_IF_DIFFERENT)

add_executable(compare_text compare_text.c)
target_link_libraries(compare_text PRIVATE compare_driver maul-ui)
target_compile_definitions(compare_text PRIVATE COMPARE_FONT_DIR="${font_dir}")

# HarfBuzz at the version Maul UI pins, from the same archive, but built as
# HarfBuzz builds itself: its own Unicode data and every part, where Maul
# UI's build leaves out what it does not use. Its own program, since both
# define the same symbols.
FetchContent_GetProperties(maul_ui_harfbuzz)
add_library(compare_harfbuzz_library STATIC ${maul_ui_harfbuzz_SOURCE_DIR}/src/harfbuzz.cc)
target_include_directories(compare_harfbuzz_library PUBLIC ${maul_ui_harfbuzz_SOURCE_DIR}/src)
target_compile_definitions(compare_harfbuzz_library PRIVATE HAVE_PTHREAD)
target_compile_options(compare_harfbuzz_library PRIVATE
    -fno-exceptions -fno-rtti -fno-threadsafe-statics)
find_package(Threads REQUIRED)
target_link_libraries(compare_harfbuzz_library PUBLIC Threads::Threads)

add_executable(compare_harfbuzz compare_harfbuzz.c)
target_link_libraries(compare_harfbuzz PRIVATE compare_driver compare_harfbuzz_library m)
target_compile_definitions(compare_harfbuzz PRIVATE COMPARE_FONT_DIR="${font_dir}")
set_target_properties(compare_harfbuzz PROPERTIES LINKER_LANGUAGE CXX)

# The full frame. Dear ImGui and RmlUi, each fetched at a fixed commit and
# built from source in Release: Dear ImGui's four sources, and RmlUi with
# its own CMake file, static, with its FreeType font engine on the
# FreeType Maul UI builds.
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG c1aaac65e896a45f81f47a4d68f9959e0f86c859 # v1.93.0
    SOURCE_SUBDIR none)
FetchContent_Declare(rmlui
    GIT_REPOSITORY https://github.com/mikke89/RmlUi.git
    GIT_TAG ba95ffe8bfb6370efb2cdcca927eaad4710c5413 # 6.3
    SOURCE_SUBDIR none)
FetchContent_MakeAvailable(imgui rmlui)

add_library(compare_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp)
target_include_directories(compare_imgui PUBLIC ${imgui_SOURCE_DIR})
target_compile_features(compare_imgui PUBLIC cxx_std_17)

add_library(Freetype::Freetype ALIAS maul_ui_freetype)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(RMLUI_FONT_ENGINE freetype CACHE STRING "" FORCE)
set(RMLUI_PRECOMPILED_HEADERS OFF CACHE BOOL "" FORCE)
add_subdirectory(${rmlui_SOURCE_DIR} rmlui EXCLUDE_FROM_ALL)

add_executable(compare_frame compare_frame.c compare_frame_rivals.cpp)
target_include_directories(compare_frame PRIVATE ${clay_SOURCE_DIR} ${imgui_SOURCE_DIR})
target_link_libraries(compare_frame PRIVATE compare_driver maul-ui compare_imgui RmlUi::RmlUi m)
target_compile_definitions(compare_frame PRIVATE COMPARE_FONT_DIR="${font_dir}")
set_target_properties(compare_frame PROPERTIES LINKER_LANGUAGE CXX CXX_STANDARD 17)
