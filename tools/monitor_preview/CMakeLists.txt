# Draws the Monitor screen on the computer with the firmware's own view and renderer, and checks it.
#
#   cmake -S tools/monitor_preview -B build/monitor_preview -G Ninja && cmake --build build/monitor_preview
#   build/monitor_preview/monitor_preview build/monitor_preview/out
cmake_minimum_required(VERSION 3.21)
project(monitor_preview LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(repo "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(MCUI_RENDER_VECTOR ON CACHE BOOL "" FORCE)
add_subdirectory("${repo}/components/mooncake-ui" mooncake-ui EXCLUDE_FROM_ALL)
find_package(ZLIB REQUIRED)  # Part of macOS.

add_executable(monitor_preview main.cpp ../talk_preview/sheet.cpp
               "${repo}/main/apps/app_monitor/view/monitor_ui.cpp"
               "${repo}/main/apps/app_monitor/model/mac_stats.cpp"
               "${repo}/main/apps/app_talk/view/stage/drift.cpp"
               "${repo}/main/apps/app_talk/view/stage/panel_brightness.cpp")
target_compile_features(monitor_preview PRIVATE cxx_std_20)
target_compile_options(monitor_preview PRIVATE -Wall -Wextra)
target_include_directories(monitor_preview PRIVATE "${repo}/main" "${repo}/main/assets/fonts" "${repo}/main/apps/app_talk"
                           "${repo}/tools/talk_preview")
target_link_libraries(monitor_preview PRIVATE mcui::core ZLIB::ZLIB)
