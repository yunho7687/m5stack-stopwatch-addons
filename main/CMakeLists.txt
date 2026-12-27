include("${CMAKE_CURRENT_LIST_DIR}/../tools/asset_baker/assets.cmake")
file(GLOB_RECURSE MY_SRCS
    "apps/*.c"
    "apps/*.cc"
    "apps/*.cpp"
    "hal/*.c"
    "hal/*.cc"
    "hal/*.cpp"
)
# This program runs on the Mac: see tools/asset_baker/assets.cmake.
list(FILTER MY_SRCS EXCLUDE REGEX "/apps/app_monitor/mac/")

set(MY_INCS
    "."
)

idf_component_register(
    SRCS 
        "main.cpp"
        ${MY_SRCS}
    INCLUDE_DIRS 
        ${MY_INCS}
    EMBED_FILES
        "assets/sfx/boot_sfx.bin"
)

idf_build_get_property(asset_python PYTHON)
stopwatch_bake_assets(${COMPONENT_LIB} "${asset_python}" "${CMAKE_CURRENT_LIST_DIR}" --rgb565-swapped)
idf_build_get_property(firmware_version PROJECT_VER)
target_compile_definitions(${COMPONENT_LIB} PRIVATE STOPWATCH_FIRMWARE_VERSION="${firmware_version}")
target_include_directories(${COMPONENT_LIB} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/apps/common/arc_top_clock"
    "${CMAKE_CURRENT_LIST_DIR}/apps/common/status_bar")

set(STOPWATCH_LAUNCHER_STRIP_ROWS 16 CACHE STRING "Launcher RGB565 strip height")
set_source_files_properties("apps/app_launcher/view/view.cpp" PROPERTIES
    COMPILE_DEFINITIONS "STOPWATCH_LAUNCHER_STRIP_ROWS=${STOPWATCH_LAUNCHER_STRIP_ROWS}")

# TinyUSB is configured by its application: here for Talk and Monitor.
idf_component_get_property(tinyusb_lib espressif__tinyusb COMPONENT_LIB)
target_include_directories(${tinyusb_lib} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/apps/common/usb")

target_compile_options(${COMPONENT_LIB} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++20>
    # A field that an initializer leaves out is zero, and the configurations of the drivers rely on that.
    -Wno-missing-field-initializers
)

# The firmware is built for debugging. The Talk screen needs full speed for a smooth picture.
file(GLOB_RECURSE talk_view_sources "apps/app_talk/view/*.cpp")
set_property(SOURCE ${talk_view_sources} APPEND PROPERTY COMPILE_OPTIONS -O2)
