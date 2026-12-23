# STM32MP257F GUI

ImGui desktop app for the STM32MP257F-DK board: an MQTT panel for subscribing and publishing, message logs, plots (ImPlot), and deep sleep interval control for the sensor devices. It also predicts machine maintenance from ESP32 vibration data (calibration, learning, health index trend and time left to warning/alarm) for many machines at once.

Machines (up to 15) can be added and removed, and their settings can be saved as JSON profiles and loaded into another machine. Machines, their learning results and subscribed topics are saved automatically every few minutes (or with the Save button) and restored on the next start. It is also possible to view logs of each machine. 

It connects to a local Mosquitto broker on `localhost:1883`.

![Whole GUI](docs/screenshot_gui.png)


Dear ImGui and ImPlot are licensed under the MIT license (see `external/imgui/LICENSE.txt` and `external/ImPlot/LICENSE`); this project is MIT licensed as well (see `LICENSE`).
