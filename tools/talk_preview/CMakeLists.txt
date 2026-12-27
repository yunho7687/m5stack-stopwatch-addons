# Draws the Talk screen on the computer with the firmware's own components and renderer, and checks it.
#
#   cmake -S tools/talk_preview -B build/talk_preview -G Ninja && cmake --build build/talk_preview
#   build/talk_preview/talk_preview build/talk_preview/out                  every scenario: sheets, checks, costs
#   build/talk_preview/talk_preview build/talk_preview/out hold             one scenario, and all of its frames
#   python3 tools/talk_preview/animate.py build/talk_preview/out/hold       makes a film of them, needs Pillow
cmake_minimum_required(VERSION 3.21)
project(talk_preview LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(repo "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(mooncake_ui "${repo}/components/mooncake-ui")
set(MCUI_RENDER_VECTOR ON CACHE BOOL "" FORCE)
add_subdirectory("${mooncake_ui}" mooncake-ui EXCLUDE_FROM_ALL)
find_package(ZLIB REQUIRED)  # Part of macOS.

file(GLOB_RECURSE view_sources CONFIGURE_DEPENDS "${repo}/main/apps/app_talk/view/*.cpp")
add_executable(talk_preview main.cpp player.cpp scenario.cpp sheet.cpp change_finder.cpp picture_checks.cpp
               command_log.cpp library_canvas.cpp
               library_display_list.cpp heap_watch.cpp ${view_sources})
target_compile_features(talk_preview PRIVATE cxx_std_20)
target_compile_options(talk_preview PRIVATE -Wall -Wextra)
target_include_directories(talk_preview PRIVATE "${repo}/main/apps/app_talk" "${repo}/main/assets/fonts")
set_source_files_properties(library_canvas.cpp library_display_list.cpp PROPERTIES INCLUDE_DIRECTORIES "${mooncake_ui}/src/render")
target_link_libraries(talk_preview PRIVATE mcui::core ZLIB::ZLIB)
