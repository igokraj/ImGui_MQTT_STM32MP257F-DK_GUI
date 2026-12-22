#include "vibration_prediction.h"
#include "imgui.h"
#include "nlohmann/json.hpp"
#include <chrono>
#include <fstream>
#include <ctime>
#include <iostream>

// called after the state of the machine has changed
// it handles IDLE, CALIBRATION, LEARNING, PREDICTING states
void Predict::add_state_log(Machine &mach)
{

    // path to the file
    std::filesystem::path path = state_logs_dir / ("StateLogs.txt");

    // get current time
    char date[256];
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::strftime(date, sizeof(date), "%d.%m.%Y %H:%M:%S", std::localtime(&in_time_t));

    // make log msg
    char log[512];
    snprintf(log, sizeof(log), "Machine: %s | Time: %s | New state: %s",
             mach.config.machine_ID.c_str(),
             date,
             state_to_string(mach.state));
    state_logs.push_back(log);

#ifdef TARGET_BOARD

    // add the log to the file

    std::ofstream file(path, std::ios::app);

    if (file.is_open())
    {
        file << log << "\n";
        file.close();
    }
    else
    {
        draw_error("Failed to open log file...");
    }
#else
    printf("\"%s\" >> %s\n", log, path.c_str());
#endif
}

// called after the HealthStatus of the machine has changed
// it handles NORMAL, WARNING, ALARM statuses
void Predict::add_health_status_log(Machine &mach)
{
    // path to the file
    std::filesystem::path path = state_logs_dir / ("StateLogs.txt");

    // get current time
    char date[256];
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::strftime(date, sizeof(date), "%d.%m.%Y %H:%M:%S", std::localtime(&in_time_t));

    // make log msg
    char log[512];
    snprintf(log, sizeof(log), "Machine: %s | Time: %s | New health status: %s",
             mach.config.machine_ID.c_str(),
             date,
             health_status_to_string(mach.monitoring.health_status));
    state_logs.push_back(log);

#ifdef TARGET_BOARD

    // add the log to the file

    std::ofstream file(path, std::ios::app);

    if (file.is_open())
    {
        file << log << "\n";
        file.close();
    }
    else
    {
        draw_error("Failed to open log file...");
    }
#else
    printf("\"%s\" >> %s\n", log, path.c_str());
#endif
}

void Predict::display_machine_logs()
{
    // path to the file
    std::filesystem::path path = state_logs_dir / ("StateLogs.txt");

    // load the content only once
    if (!state_logs_loaded)
    {
        state_logs_loaded = true;

        std::ifstream file(path);
        std::string line;

        // get the content of the .txt file into memory
        while (std::getline(file, line))
        {
            state_logs.push_back(line);
        }
    }

    if (state_logs.empty())
    {
        ImGui::TextDisabled("No logs yet...");
        return;
    }

    // ********** CLEAR MACHINE LOGS POPUP **********

    const char *popup_clear_logs = "Confirm clearing logs";

    if (ImGui::Button("Clear logs"))
    {
        ImGui::OpenPopup(popup_clear_logs);
    }
    ImGui::SetItemTooltip("Removes all the logs from the file");

    if (ImGui::BeginPopupModal(popup_clear_logs, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("Remove machine logs?");
        ImGui::Text("All data will be lost...");
        ImGui::Spacing();

        if (ImGui::Button("Yes"))
        {
            // get current time
            char date[32];
            auto now = std::chrono::system_clock::now();
            auto in_time_t = std::chrono::system_clock::to_time_t(now);
            std::strftime(date, sizeof(date), "%d.%m.%Y %H:%M:%S", std::localtime(&in_time_t));

            char log_clear_msg[64];
            snprintf(log_clear_msg, sizeof(log_clear_msg), "Machine logs cleared at %s", date);

            // trunc -> remove the old content of the file
            std::ofstream file(path, std::ios::trunc);

            if (file.is_open())
            {
                file << log_clear_msg << "\n";
            }
            else
            {
                draw_error("Failed to open log file...");
            }

            // clear the logs in memory too, leave only the info about the time of clearing
            state_logs.clear();
            state_logs.push_back(log_clear_msg);

            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::Separator();

    // display all lines of the .txt file
    for (const std::string &line : state_logs)
    {
        ImGui::TextUnformatted(line.c_str());
    }
}
