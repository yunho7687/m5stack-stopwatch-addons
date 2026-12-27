function(stopwatch_bake_assets target python main_dir)
    set(tools "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(output_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/stopwatch_assets")
    set(images
        go_home_guide icon_bat_lightning icon_indicator_left icon_indicator_right icon_monitor icon_setup icon_talk)

    target_include_directories(${target} PRIVATE "${output_dir}" "${main_dir}/assets/fonts")
    foreach(asset IN LISTS images)
        get_filename_component(name "${asset}" NAME)
        set(input "${main_dir}/assets/images/${asset}.pam")
        set(output "${output_dir}/${name}.h")
        add_custom_command(
            OUTPUT "${output}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${output_dir}"
            COMMAND "${python}" "${tools}/bake_image.py" "${input}" "${output}" ${ARGN}
            DEPENDS "${input}" "${tools}/bake_image.py"
            VERBATIM
        )
        target_sources(${target} PRIVATE "${output}")
    endforeach()

    set(drive "${output_dir}/script_drive_image.h")
    set(scripts_dir "${main_dir}/apps/app_talk/scripts")
    set(scripts "${scripts_dir}/Use StopWatch Mic - Mac.command" "${scripts_dir}/Use StopWatch Mic - Windows.cmd")
    # The program for the Mac can only be built on one. Elsewhere the drive has no monitor.
    if(CMAKE_HOST_APPLE)
        set(monitor_dir "${main_dir}/apps/app_monitor/mac")
        set(monitor "${CMAKE_CURRENT_BINARY_DIR}/generated/Start Monitor - Mac.command")
        add_custom_command(
            OUTPUT "${monitor}"
            COMMAND "${python}" "${monitor_dir}/bake.py" "${monitor}"
            DEPENDS "${monitor_dir}/bake.py" "${monitor_dir}/start.sh" "${monitor_dir}/stopwatch_monitor.c"
            VERBATIM
        )
        list(APPEND scripts "${monitor}")
    endif()
    add_custom_command(
        OUTPUT "${drive}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${output_dir}"
        COMMAND "${python}" "${tools}/bake_drive.py" "${drive}" STOPWATCH ${scripts}
        DEPENDS ${scripts} "${tools}/bake_drive.py"
        VERBATIM
    )
    target_sources(${target} PRIVATE "${drive}")
endfunction()
