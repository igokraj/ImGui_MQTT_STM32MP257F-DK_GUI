cmake_minimum_required(VERSION 3.16)
project(STM32MP257F_GUI CXX)
set(CMAKE_CXX_STANDARD 17)

find_package(glfw3 REQUIRED)
find_package(nlohmann_json 3 REQUIRED)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/external/imgui)
set(IMGUI_BACKENDS ${CMAKE_SOURCE_DIR}/external/backends)
set(IMPLOT_DIR ${CMAKE_SOURCE_DIR}/external/ImPlot)


add_executable(app
    src/main.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_stdlib.cpp
    ${IMGUI_BACKENDS}/imgui_impl_glfw.cpp
    ${IMGUI_BACKENDS}/imgui_impl_opengl3.cpp
    ${IMPLOT_DIR}/implot.cpp
    ${IMPLOT_DIR}/implot_items.cpp
    # src/additions/calculator.cpp
    src/additions/clock.cpp
    src/additions/poweroff.cpp
    src/mqtt/mosquitto_client.cpp
    src/mqtt/mosquitto_logs.cpp
    src/prediction/states/vibration_states.cpp
    src/prediction/controls/machine_list_controls.cpp
    src/prediction/gui/vibration_settings.cpp
    src/prediction/gui/popups.cpp
    src/prediction/gui/prediction_plot.cpp
    src/prediction/process_mqtt_msg.cpp
    src/prediction/states/vibration_calibration.cpp
    src/prediction/states/vibration_learning.cpp
    src/prediction/states/vibration_monitor.cpp
    src/temperature/process_temperature.cpp
    src/current/process_current.cpp
    src/app_data/program_data.cpp
    src/app_data/settings_profiles.cpp
    src/app_data/save_logs.cpp
    include/additions/acess_pin.h
    src/additions/acess_pin.cpp
)
target_include_directories(app PRIVATE 

${CMAKE_SOURCE_DIR}/include
${CMAKE_SOURCE_DIR}/include/additions
${CMAKE_SOURCE_DIR}/include/mqtt
${CMAKE_SOURCE_DIR}/include/prediction
${IMGUI_DIR} 
${IMGUI_BACKENDS}
${IMPLOT_DIR})

target_link_libraries(app PRIVATE mosquitto)
target_link_libraries(app PRIVATE nlohmann_json::nlohmann_json)

if(CMAKE_CROSSCOMPILING)

    # STM32MP257F: OpenGL ES 3
    target_compile_definitions(app PRIVATE IMGUI_IMPL_OPENGL_ES3 GLFW_INCLUDE_ES3)
    target_link_libraries(app PRIVATE glfw GLESv2 EGL)

else()

    # PC: OpenGL
    find_package(OpenGL REQUIRED)
    target_link_libraries(app PRIVATE glfw OpenGL::GL)

endif()

# Testing features for poweroff.cpp
target_compile_definitions(app PRIVATE
	# TARGET_BOARD
)

# GUI uses a "poweroff" command printed by pressing a button, so this
# a safeguard for testing the system on PC 
option(TARGET_BOARD "Build for STM32MP257F-DK" OFF)
if(TARGET_BOARD)
  target_compile_definitions(stm32-gui PRIVATE TARGET_BOARD)
endif()