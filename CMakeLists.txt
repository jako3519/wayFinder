cmake_minimum_required(VERSION 3.16)
project(bike_computer C)

# LVGL's CMake enables C++. Some hosts default to clang++ without libstdc++.
if(NOT CMAKE_CXX_COMPILER AND EXISTS "/usr/bin/g++")
    set(CMAKE_CXX_COMPILER "/usr/bin/g++" CACHE FILEPATH "" FORCE)
endif()
if(CMAKE_C_COMPILER_ID STREQUAL "Clang" AND EXISTS "/usr/bin/gcc")
    set(CMAKE_C_COMPILER "/usr/bin/gcc" CACHE FILEPATH "" FORCE)
    set(CMAKE_CXX_COMPILER "/usr/bin/g++" CACHE FILEPATH "" FORCE)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include(FetchContent)
set(LV_BUILD_CONF_PATH ${CMAKE_CURRENT_SOURCE_DIR}/sim/lv_conf.h CACHE PATH "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG v9.3.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(lvgl)

find_package(SDL2 REQUIRED)

set(BIKE_CORE_SRC
    components/bike_core/src/bike_geo.c
    components/bike_core/src/bike_nmea.c
    components/bike_core/src/bike_gpx.c
    components/bike_core/src/bike_gps.c
    components/bike_core/src/bike_ride.c
    components/bike_core/src/bike_nav.c
    components/bike_core/src/bike_roads.c
    components/bike_core/src/bike_vmap.c
    components/bike_core/src/bike_ble_proto.c
    components/bike_core/src/bike_ble_session.c
    components/bike_core/src/bike_tiles.c
    components/bike_core/src/bike_sensors.c
    components/bike_core/src/bike_power.c
    components/bike_core/src/bike_record.c
    components/bike_core/src/bike_fields.c
    components/bike_core/src/power_model.c
    components/bike_core/src/bike_i18n.c
    components/bike_core/src/strings_da.c
    components/bike_core/src/strings_en.c
    components/bike_core/src/bike_app.c
)

add_library(bike_core STATIC ${BIKE_CORE_SRC})
target_include_directories(bike_core PUBLIC
    components/bike_core/include
)
if(UNIX)
    target_link_libraries(bike_core PUBLIC m)
endif()

add_executable(bike_tests
    tests/test_bike.c
    components/bike_core/src/bike_geo.c
    components/bike_core/src/bike_nmea.c
    components/bike_core/src/bike_gpx.c
    components/bike_core/src/bike_gps.c
    components/bike_core/src/bike_ride.c
    components/bike_core/src/bike_nav.c
    components/bike_core/src/bike_vmap.c
    components/bike_core/src/bike_ble_proto.c
    components/bike_core/src/bike_ble_session.c
    components/bike_core/src/bike_tiles.c
    components/bike_core/src/bike_sensors.c
    components/bike_core/src/bike_power.c
    components/bike_core/src/bike_fields.c
    components/bike_core/src/power_model.c
    components/bike_core/src/bike_i18n.c
    components/bike_core/src/strings_da.c
    components/bike_core/src/strings_en.c
)
target_include_directories(bike_tests PRIVATE components/bike_core/include tests)
if(UNIX)
    target_link_libraries(bike_tests PRIVATE m)
endif()

add_executable(bike_sim
    sim/main.c
    sim/board_sim.c
    components/bike_ui/src/bike_ui.c
    components/bike_ui/src/bike_map.c
    components/bike_ui/src/bike_theme.c
    components/bike_ui/fonts/font_ui_9.c
    components/bike_ui/fonts/font_ui_11.c
    components/bike_ui/fonts/font_ui_12.c
    components/bike_ui/fonts/font_ui_13.c
    components/bike_ui/fonts/font_ui_14.c
    components/bike_ui/fonts/font_ui_16.c
    components/bike_ui/fonts/font_ui_17.c
    components/bike_ui/fonts/font_ui_18.c
    components/bike_ui/fonts/font_ui_22.c
    components/bike_ui/fonts/font_ui_26.c
    components/bike_ui/fonts/font_ui_28.c
    components/bike_ui/fonts/font_num_28.c
    components/bike_ui/fonts/font_num_32.c
    components/bike_ui/fonts/font_num_34.c
    components/bike_ui/fonts/font_num_42.c
    components/bike_ui/fonts/font_num_56.c
    components/bike_ui/fonts/font_num_64.c
    components/bike_ui/fonts/font_num_84.c
    components/bike_ui/fonts/font_num_108.c
)
target_include_directories(bike_sim PRIVATE
    components/bike_core/include
    components/bike_ui/include
    sim
    ${lvgl_SOURCE_DIR}
    ${lvgl_SOURCE_DIR}/src
)
target_link_libraries(bike_sim PRIVATE bike_core lvgl SDL2::SDL2)
if(WIN32)
    target_link_libraries(bike_sim PRIVATE ws2_32 user32)
    add_custom_command(TARGET bike_sim POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/bike_sim.exe.manifest
            $<TARGET_FILE_DIR:bike_sim>/bike_sim.exe.manifest)
endif()
if(UNIX)
    target_link_libraries(bike_sim PRIVATE ${CMAKE_DL_LIBS})
endif()
if(MINGW)
    # Keep the Windows drop free of libgcc and libstdc++ DLLs.
    target_link_options(bike_sim PRIVATE -static-libgcc -static-libstdc++)
    # MinGW's compiler driver appends -lwinpthread after the other libraries.
    # Link the static archive last so that later reference does not import the DLL.
    target_link_libraries(bike_sim PRIVATE -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic)
endif()
target_compile_definitions(bike_sim PRIVATE LV_CONF_INCLUDE_SIMPLE BIKE_SIM_DEMO=1)
target_include_directories(lvgl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/sim)

enable_testing()
add_test(NAME bike_unit COMMAND bike_tests ${CMAKE_CURRENT_SOURCE_DIR}/data/aarhus.gpx)
