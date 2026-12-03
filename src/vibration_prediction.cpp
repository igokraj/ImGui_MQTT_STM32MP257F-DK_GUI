#include "vibration_prediction.h"
#include "imgui.h"
#include "imgui_stdlib.h" // InputText for std::string
#include "nlohmann/json.hpp"

void Predict::give_machine_data(Machine &mach)
{
    // Shorter name for the settings of this machine
    MachineConfig &cfg = mach.config;

    ImGui::Text("Machine: %s", cfg.machine_ID.c_str());
    ImGui::Text("MQTT topic: %s", cfg.machine_topic.c_str());

    ImGui::SeparatorText("Standstill calibration");
    ImGui::InputDouble("Calibration time [s]", &cfg.noise_calibration_time_s, 0.0, 0.0, "%.1f");
    ImGui::SetItemTooltip("How long to measure the vibration while the machine is stopped.\nThis gives the background noise level.");
    ImGui::InputDouble("Running threshold [x noise]", &cfg.running_threshold_multiplier, 0.0, 0.0, "%.2f");
    ImGui::SetItemTooltip("How many times stronger than the noise the vibration must be\nto treat the machine as running.");

    ImGui::SeparatorText("Learning");
    ImGui::InputInt("Min measurements", &cfg.min_learning_measurements, 0);
    ImGui::SetItemTooltip("Minimum number of measurements of the healthy, running machine\nneeded to finish learning.");
    ImGui::InputDouble("Min learning time [h]", &cfg.min_learning_time_h, 0.0, 0.0, "%.1f");
    ImGui::SetItemTooltip("Minimum time of learning how the healthy machine vibrates.");

    ImGui::SeparatorText("Monitoring");
    ImGui::InputInt("Averaging count", &cfg.health_index_averaging_count, 0);
    ImGui::SetItemTooltip("How many last health index values are averaged.\nMore = smoother, but slower to react.");
    ImGui::InputInt("Trend points", &cfg.trend_point_count, 0);
    ImGui::SetItemTooltip("How many last history points are used to calculate the trend.");
    ImGui::InputInt("Min points for prediction", &cfg.min_points_for_prediction, 0);
    ImGui::SetItemTooltip("How many history points are needed before the remaining life is predicted.");
    ImGui::InputDouble("History interval [min]", &cfg.history_point_interval_min, 0.0, 0.0, "%.1f");
    ImGui::SetItemTooltip("One point is saved to the history every this many minutes.");

    ImGui::SeparatorText("Limits");
    ImGui::InputDouble("Warning health index", &cfg.warning_health_index, 0.0, 0.0, "%.2f");

    ImGui::SetItemTooltip("Warning when the vibration is this many times higher than for the healthy machine.");
    ImGui::InputDouble("Alarm health index", &cfg.alarm_health_index, 0.0, 0.0, "%.2f");
    ImGui::SetItemTooltip("Alarm when the vibration is this many times higher than for the healthy machine.");

    // Alarm can't be lower than warning
    if (cfg.alarm_health_index < cfg.warning_health_index)
        cfg.alarm_health_index = cfg.warning_health_index;

    // Warning must be at least 1.0
    if (cfg.warning_health_index < 1.0)
        cfg.warning_health_index = 1.0;

    // Don't allow values below 1
    if (cfg.noise_calibration_time_s < 1.0)
        cfg.noise_calibration_time_s = 1.0;
    if (cfg.running_threshold_multiplier < 1.0)
        cfg.running_threshold_multiplier = 1.0;
    if (cfg.min_learning_measurements < 1)
        cfg.min_learning_measurements = 1;
    if (cfg.min_learning_time_h < 1.0)
        cfg.min_learning_time_h = 1.0;
    if (cfg.health_index_averaging_count < 1)
        cfg.health_index_averaging_count = 1;
    if (cfg.trend_point_count < 1)
        cfg.trend_point_count = 1;
    if (cfg.min_points_for_prediction < 1)
        cfg.min_points_for_prediction = 1;
    if (cfg.history_point_interval_min < 1.0)
        cfg.history_point_interval_min = 1.0;
}

void Predict::draw_config_table()
{
    if (ImGui::BeginTabBar("Machines"))
    {
        for (int i = 0; i < machine_count; i++)
        {
            char label[32];
            snprintf(label, sizeof(label), "Machine %d", i + 1);

            if (ImGui::BeginTabItem(label))
            {
                // Content of the tab for machines[i]
                give_machine_data(machines[i]);
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }
}


void Predict::break_json(const std::string &msg, Machine &mach)
{
    // Shorter name for the last sample of this machine
    VibrationSample_received &sample = mach.esp32_sample;

    // Text -> JSON (false = no exception if the text is not a valid JSON)
    nlohmann::json j = nlohmann::json::parse(msg, nullptr, false);

    if (j.is_discarded())
    {
        return;
    }

    // Names of the fields in the JSON for the X, Y, Z axes (must be the same as in the ESP32 code)
    const char *rms[3] = { "rms_x", "rms_y", "rms_z" };
    const char *crest[3] = { "crest_x", "crest_y", "crest_z" };
    const char *kurt[3] = { "kurt_x", "kurt_y", "kurt_z" };

    for (int axis = 0; axis < 3; axis++)
    {
        if (j.contains(rms[axis]) && j[rms[axis]].is_number())
        {
            sample.rms[axis] = j[rms[axis]].get<double>();
        }

        if (j.contains(crest[axis]) && j[crest[axis]].is_number())
        {
            sample.crest[axis] = j[crest[axis]].get<double>();
        }

        if (j.contains(kurt[axis]) && j[kurt[axis]].is_number())
        {
            sample.kurt[axis] = j[kurt[axis]].get<double>();
        }
    }
}
void Predict::pass_payload(const std::string &topic, const std::string &payload)
{
    for (int i = 0; i < machine_count; i++)
    {
        // Message is for this machine -> check the next one
        if (topic == machines[i].config.machine_topic)
        {
            break_json(payload, machines[i]);
            return;
        }
        
    }
}

