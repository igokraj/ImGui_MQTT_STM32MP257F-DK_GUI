#include "vibration_prediction.h"
#include "imgui.h"
#include "colors/colors.h"
#include "nlohmann/json.hpp"
#include <fstream>
#include <string>

// functions definitions
static void draw_days_left(const char *label, double days);
static void draw_status_diode(ImU32 colour);
static void draw_tab_dot_vib(Machine &mach);

// ********** MACHINE SETTINGS **********

void Predict::give_machine_data(Machine &mach)
{
    // Shorter name for the settings of this machine
    MachineConfig &cfg = mach.config;

    ImGui::SeparatorText("Machine ID");
    ImGui::Text("Machine: ID%s", cfg.machine_ID.c_str());
    ImGui::Text("MQTT topic: %s", cfg.vib_machine_topic.c_str());

    ImGui::SeparatorText("Standstill calibration");
    ImGui::InputInt("Calibration samples", &cfg.min_noise_calibration_samples, 0);
    ImGui::SetItemTooltip("How many measurements to take while the machine is stopped.\nThis gives the background noise level.\nMin: 1");

    ImGui::InputDouble("Running threshold [x noise]", &cfg.running_threshold_multiplier, 0.0, 0.0, "%.2f");
    ImGui::SetItemTooltip("How many times stronger than the noise the vibration must be\nto treat the machine as running.\nMin: 1.0");

    ImGui::SeparatorText("Learning");
    ImGui::InputInt("Min measurements", &cfg.min_learning_measurements, 0);
    ImGui::SetItemTooltip("Minimum number of measurements of the healthy, running machine\nneeded to finish learning.\nMin: 1");

    ImGui::InputDouble("Min learning time [h]", &cfg.min_learning_time_h, 0.0, 0.0, "%.1f");
    ImGui::SetItemTooltip("Minimum time of learning how the healthy machine vibrates.\nMin: 1.0 h");

    ImGui::SeparatorText("Monitoring");
    ImGui::InputInt("Averaging count", &cfg.health_index_averaging_count, 0);
    ImGui::SetItemTooltip("How many last health index values are averaged.\nMore = smoother, but slower to react.\nMin: 1");

    ImGui::InputDouble("History interval [min]", &cfg.history_point_interval_min, 0.0, 0.0, "%.1f");
    ImGui::SetItemTooltip("One point is saved to the history every this many minutes.\nMin: 1.0 min");

    ImGui::InputDouble("Trend window [h]", &cfg.slope_time_measurement_h, 0.0, 0.0, "%.2f");
    ImGui::SetItemTooltip("How many last hours of the history are used to calculate the trend.\nMin: 2 history points (2 x history interval).");

    // calculated from the two values above
    int points_in_window = (int)(cfg.slope_time_measurement_h * 60.0 / cfg.history_point_interval_min);
    ImGui::Text("Points in trend window: %d", points_in_window);

    ImGui::SeparatorText("Limits");
    ImGui::InputDouble("Warning health index", &cfg.warning_health_index, 0.0, 0.0, "%.2f");
    ImGui::SetItemTooltip("Warning when the vibration is this many times higher than for the healthy machine.\nMin: 1.0");

    ImGui::InputDouble("Alarm health index", &cfg.alarm_health_index, 0.0, 0.0, "%.2f");
    ImGui::SetItemTooltip("Alarm when the vibration is this many times higher than for the healthy machine.\nMin: warning health index");

    // Alarm can't be lower than warning
    if (cfg.alarm_health_index < cfg.warning_health_index)
        cfg.alarm_health_index = cfg.warning_health_index;

    // Warning must be at least 1.0
    if (cfg.warning_health_index < 1.0)
        cfg.warning_health_index = 1.0;

    // Don't allow values below 1
    if (cfg.min_noise_calibration_samples < 1)
        cfg.min_noise_calibration_samples = 1;
    if (cfg.running_threshold_multiplier < 1.0)
        cfg.running_threshold_multiplier = 1.0;
    if (cfg.min_learning_measurements < 1)
        cfg.min_learning_measurements = 1;
    if (cfg.min_learning_time_h < 1.0)
        cfg.min_learning_time_h = 1.0;

    // Trend window must be at least 2 history points
    if (cfg.slope_time_measurement_h < 2.0 * cfg.history_point_interval_min / 60)
        cfg.slope_time_measurement_h = 2.0 * cfg.history_point_interval_min / 60;

    if (cfg.health_index_averaging_count < 1)
        cfg.health_index_averaging_count = 1;
    if (cfg.history_point_interval_min < 1.0)
        cfg.history_point_interval_min = 1.0;
}

// ********** MACHINES TABS **********

void Predict::draw_config_table()
{
    // error and info popup - must be drawn every frame
    draw_error();
    draw_info();

    ImGui::SeparatorText("Machines");

    // ---------- LEFT: list of machines ----------

    ImGui::BeginChild("machine_list", ImVec2(360, 0),
                      ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);

    const char *popup_remove = "Confirm remove machine";

    // drag and drop of the rows
    int dragged_row = -1; // row held by the mouse
    int hovered_row = -1; // row under the mouse

    for (int i = 0; i < (int)machines.size(); i++)
    {
        // each machine has a button to remove it (the popup is drawn once, after the loop)
        if (ImGui::Button(("X##" + std::to_string(i)).c_str()))
        {
            // this variable is obligatory in this case because
            // the popup window with the confirmation is outside the for loop
            machine_to_remove = i; // remember which machine has been clicked
            ImGui::OpenPopup(popup_remove);
        }
        ImGui::SetItemTooltip("Removes this machine");

        ImGui::SameLine();

        // !!! After removing a machine, the other machines keep their IDs (they are not renumbered)
        char label[32];
        snprintf(label, sizeof(label), "Machine ID%s    ", machines[i].config.machine_ID.c_str()); // spaces = room for the dot

        // row as high as the X button -> rows touch each other without gaps
        // (with gaps, the mouse between rows hovers nothing and dragging jumps to the top)
        if (ImGui::Selectable(label, selected_machine == i, 0, ImVec2(0.0f, ImGui::GetFrameHeight())))
        {
            selected_machine = i;
            machines[i].monitoring.plot_fitted = false; // fit the plot to this machine's history
        }

        // DRAG AND DROP
        // remember which row is held and which row is under the mouse
        if (ImGui::IsItemActive())
        {
            dragged_row = i;
        }
        if (ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()))
        {
            hovered_row = i;
        }

        // dot at the right edge of the row, for every machine
        draw_tab_dot_vib(machines[i]);

        ImGui::SetItemTooltip(
            "Black dot -> no info\nGreen dot -> NORMAL\nOrange dot -> WARNING\nRed dot -> ALARM");
    }

    // DRAG AND DROP
    if (dragged_row >= 0 && hovered_row >= 0 && hovered_row != dragged_row)
    {
        int n_next = dragged_row + (hovered_row < dragged_row ? -1 : 1);

        std::swap(machines[dragged_row], machines[n_next]);

        // the selection follows the moved machine
        if (selected_machine == dragged_row)
        {
            selected_machine = n_next;
        }
        else if (selected_machine == n_next)
        {
            selected_machine = dragged_row;
        }
    }

    // ********** REMOVE MACHINE POPUP **********

    if (ImGui::BeginPopupModal(popup_remove, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("Remove machine ID%s?", machines[machine_to_remove].config.machine_ID.c_str());
        ImGui::Text("All the data will be lost...");
        ImGui::Spacing();

        if (ImGui::Button("Yes"))
        {
            remove_machine(machine_to_remove);
            machine_to_remove = -1; // reset the variable
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // ****************************************

    // button to add another machine
    if (ImGui::Button("+"))
    {
        add_machine();
    }
    ImGui::SetItemTooltip("Adds another machine\nMax. number of machines is: %d", max_number_of_machines);

    ImGui::EndChild();

    ImGui::SameLine();

    // ---------- RIGHT: details of the selected machine ----------

    ImGui::BeginChild("machine_details", ImVec2(0, 0), ImGuiChildFlags_Borders);

    int i = selected_machine;

    switch (machines[i].state)
    {
    case MachineState::IDLE:
    {
        if (ImGui::Button("CALIBRATE"))
        {
            start_calibration(machines[i]);
        }
        ImGui::SetItemTooltip("Machine must be STOPPED. Measures the background noise");
        break;
    }

    case MachineState::CALIBRATION:

    {
        int samples = machines[i].baseline.standstill_rms.sample_count();
        int total = machines[i].config.min_noise_calibration_samples;

        ImGui::Text("Keep the machine stopped, calibrating...");
        ImGui::ProgressBar((float)samples / total);
        ImGui::Text("Samples: %d / %d", samples, total);
        break;
    }

    case MachineState::LEARNING:
    {
        if (machines[i].baseline.calibrating_finished)
        {
            if (!machines[i].baseline.start_learning)
            {
                ImGui::Text("Machine is calibrated");
                ImGui::Text("Start the machine and press \"LEARNING\" button to start learning");
                if (ImGui::Button("LEARNING"))
                {
                    start_learning(machines[i]);
                }
                ImGui::SetItemTooltip("Machine must be RUNNING. Learns its normal vibration");
            }
            else
            {
                // SAMPLES BAR

                int samples = machines[i].baseline.healthy_rms.sample_count();
                int total = machines[i].config.min_learning_measurements;

                // TIME BAR

                // get the learning phase start time
                double start_time = machines[i].baseline.phase_start_time_s;
                // h -> s (how much time must pass)
                double learning_time_s = machines[i].config.min_learning_time_h * 3600.0;
                double elapsed_s = get_time_s() - start_time;

                ImGui::Text("System is learning...");

                ImGui::SeparatorText("Time:");
                if (elapsed_s < learning_time_s)
                {
                    ImGui::ProgressBar(elapsed_s / learning_time_s);
                }
                else
                {
                    ImGui::Text("Learning time passed");
                }

                ImGui::SeparatorText("Samples:");
                if (samples < total)
                {
                    ImGui::ProgressBar((float)samples / total);
                    ImGui::Text("Samples: %d / %d", samples, total);
                }
                else
                {
                    ImGui::Text("Samples collected");
                }
            }
        }
        break;
    }

    case MachineState::PREDICTING:
    {
        MonitoringResult &res = machines[i].monitoring;
        PredictionResult &d = machines[i].days;

        ImGui::SeparatorText("Machine ON/OFF");

        if (!res.is_machine_running)
        {
            ImGui::TextColored(ImVec4_orange, "Machine is STOPPED");
        }
        else
        {
            ImGui::TextColored(ImVec4_green, "Machine is RUNNING");
        }
        ImGui::SetItemTooltip("Running when RMS > %.3f\n(noise from calibration x %.1f)",
                              machines[i].baseline.running_rms_threshold,
                              machines[i].config.running_threshold_multiplier);

        ImGui::SeparatorText("Machine's state and prediction");

        // machine status with colour
        switch (res.health_status)
        {
        case HealthStatus::NORMAL:
            ImGui::TextColored(ImVec4_green, "Status: NORMAL");
            draw_status_diode(ImU32_green);
            break;
        case HealthStatus::WARNING:
            ImGui::TextColored(ImVec4_orange, "Status: WARNING");
            draw_status_diode(ImU32_orange);
            break;
        case HealthStatus::ALARM:
            ImGui::TextColored(ImVec4_red, "Status: ALARM");
            draw_status_diode(ImU32_red);
            break;
        default:
            ImGui::Text("Status: UNKNOWN");
            break;
        }

        ImGui::Text("Health index: %.2f", res.health_index_averaged);
        ImGui::SetItemTooltip("1.00 = healthy machine\nWarning at %.2f, alarm at %.2f",
                              machines[i].config.warning_health_index,
                              machines[i].config.alarm_health_index);

        if (!res.start_prediction)
        {
            ImGui::Text("Collecting history: %d points", (int)res.health_index_history.size());
        }

        draw_days_left("Warning threshold", d.days_left_warning);
        ImGui::SetItemTooltip("Estimate from the linear trend, not a guarantee");
        draw_days_left("Alarm threshold", d.days_left_alarm);
        ImGui::SetItemTooltip("Estimate from the linear trend, not a guarantee");

        draw_prediction_plot(machines[i]);
        break;
    }

    default:
        break;
    }

    // Content of the tab for machines[i]
    if (machines[i].state != MachineState::PREDICTING ||
        ImGui::CollapsingHeader("Settings"))
    {
        give_machine_data(machines[i]);
    }

    // ********** RESTART THE LEARNING PROCESS **********

    ImGui::Spacing();
    ImGui::SeparatorText("Relearn system");

    const char *popup_relearn = "Confirm relearn";

    if (ImGui::Button("Relearn"))
    {
        if (machines[i].state != MachineState::PREDICTING)
        {
            draw_error("There is nothing to relearn, finish the learning first...");
        }
        else
        {
            ImGui::OpenPopup(popup_relearn);
        }
    }
    ImGui::SetItemTooltip("Keep the calibration data, repeat the learning phase");

    if (ImGui::BeginPopupModal(popup_relearn, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {

        ImGui::Text("Relearn machine ID%s?", machines[i].config.machine_ID.c_str());
        ImGui::Text("All learning data will be lost...");
        ImGui::Spacing();

        if (ImGui::Button("Yes"))
        {
            relearn_machine(machines[i]);
            draw_info(("Machine ID" + machines[i].config.machine_ID +
                       ": learning data cleared.\nStart the machine and press LEARNING.")
                          .c_str());
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // ****************************************

    // ********** RESTART THE WHOLE PROCESS **********

    ImGui::Spacing();
    ImGui::SeparatorText("Restart system");

    const char *popup_reset = "Confirm restart";

    if (ImGui::Button("RESET"))
    {
        ImGui::OpenPopup(popup_reset);
    }
    ImGui::SetItemTooltip("Clears: calibration, learning and settings");

    if (ImGui::BeginPopupModal(popup_reset, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {

        ImGui::Text("Reset machine ID%s?", machines[i].config.machine_ID.c_str());
        ImGui::Text("All calibration, learning and prediction data will be lost...");
        ImGui::Spacing();

        if (ImGui::Button("Yes"))
        {
            reset_machine(machines[i]);
            draw_info(("Machine ID" + machines[i].config.machine_ID + " has been reset.").c_str());
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // ****************************************

    // ********** SAVE MACHINES CONFIGURATION **********

    ImGui::SeparatorText("Save machines settings");

    char profile_name[64] = "";

    if (ImGui::Button("Save settings"))
    {
        snprintf(profile_name, sizeof(profile_name), "ID%s", machines[i].config.machine_ID.c_str());
        save_settings(machines[i], profile_name);
    }
    ImGui::SetItemTooltip("Save settings of the machine ID%s into json file", machines[i].config.machine_ID.c_str());

    // ****************************************

    // ********** LOAD MACHINES CONFIGURATION **********

    ImGui::SeparatorText("Load machine settings");

    // list of available settings
    const char *preview = "Select profile";
    if (selected_profile >= 0)
    {
        preview = saved_profiles[selected_profile].c_str();
    }

    if (ImGui::BeginCombo("Available settings", preview))
    {
        for (int p = 0; p < (int)saved_profiles.size(); p++)
        {
            if (ImGui::Selectable(saved_profiles[p].c_str(), selected_profile == p))
            {
                selected_profile = p; // remember which profile was clicked
            }
            // preview of the profile values on hover
            if (ImGui::BeginItemTooltip())
            {
                std::ifstream f(settings_dir / (saved_profiles[p] + ".json"));
                std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

                ImGui::TextUnformatted(text.c_str());
                ImGui::EndTooltip();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();

    if (ImGui::Button("Load"))
    {
        if (selected_profile < 0)
        {
            draw_error("Select a profile first...");
        }
        else
        {
            // get setting from profile which was clicked
            // it is indicated by selected_profile
            get_settings(machines[i], saved_profiles[selected_profile]);
        }
    }
    ImGui::SetItemTooltip("Loads the settings from the list into the currently chosen machine");

    ImGui::EndChild();
}

// ----------------- FUNCTIONS -----------------

// ********** SAVE MACHINE SETTINGS TO FILE **********

// save user settings into json file
void Predict::save_settings(Machine &mach, const std::string &name)
{
    MachineConfig &cfg = mach.config;

    nlohmann::ordered_json json;

    json["name"] = name;

    json["min_noise_calibration_samples"] = cfg.min_noise_calibration_samples;
    json["running_threshold_multiplier"] = cfg.running_threshold_multiplier;
    json["min_learning_measurements"] = cfg.min_learning_measurements;
    json["min_learning_time_h"] = cfg.min_learning_time_h;
    json["health_index_averaging_count"] = cfg.health_index_averaging_count;
    json["warning_health_index"] = cfg.warning_health_index;
    json["alarm_health_index"] = cfg.alarm_health_index;
    json["slope_time_measurement_h"] = cfg.slope_time_measurement_h;
    json["history_point_interval_min"] = cfg.history_point_interval_min;
    json["max_temperature"] = cfg.max_temperature;

    std::filesystem::path path = settings_dir / (name + ".json");

    std::ofstream json_file(path);
    if (!json_file.is_open())
    {
        draw_error("Failed to save settings...");
        return;
    }
    // write the machine profile to its own file
    json_file << json.dump(4) << std::endl;

    // store the name of the saved profile so it can be accessed later
    // (tells which files we have)
    saved_profiles.push_back(name);

    draw_info("Successfully saved settings for machine\nIt is now available in the list below");
}

// ********** GET MACHINE SETTINGS FROM FILE **********

// get user settings from json file (for example to put it into another machine settings)
void Predict::get_settings(Machine &mach, const std::string &name)
{

    MachineConfig &cfg = mach.config;

    std::filesystem::path path = settings_dir / (name + ".json");
    std::ifstream file(path);

    if (!file.is_open())
    {
        draw_error("Failed to open file...");
        return;
    }

    nlohmann::ordered_json j;

    try
    {
        j = nlohmann::ordered_json::parse(file);

        // put json data into machine settings (wrong value -> setting stays as it was)

        // int values
        if (j.contains("min_noise_calibration_samples") && j["min_noise_calibration_samples"].is_number_integer())
        {
            cfg.min_noise_calibration_samples = j["min_noise_calibration_samples"].get<int>();
        }
        if (j.contains("min_learning_measurements") && j["min_learning_measurements"].is_number_integer())
        {
            cfg.min_learning_measurements = j["min_learning_measurements"].get<int>();
        }
        if (j.contains("health_index_averaging_count") && j["health_index_averaging_count"].is_number_integer())
        {
            cfg.health_index_averaging_count = j["health_index_averaging_count"].get<int>();
        }

        // double values
        if (j.contains("running_threshold_multiplier") && j["running_threshold_multiplier"].is_number())
        {
            cfg.running_threshold_multiplier = j["running_threshold_multiplier"].get<double>();
        }
        if (j.contains("min_learning_time_h") && j["min_learning_time_h"].is_number())
        {
            cfg.min_learning_time_h = j["min_learning_time_h"].get<double>();
        }
        if (j.contains("warning_health_index") && j["warning_health_index"].is_number())
        {
            cfg.warning_health_index = j["warning_health_index"].get<double>();
        }
        if (j.contains("alarm_health_index") && j["alarm_health_index"].is_number())
        {
            cfg.alarm_health_index = j["alarm_health_index"].get<double>();
        }
        if (j.contains("slope_time_measurement_h") && j["slope_time_measurement_h"].is_number())
        {
            cfg.slope_time_measurement_h = j["slope_time_measurement_h"].get<double>();
        }
        if (j.contains("history_point_interval_min") && j["history_point_interval_min"].is_number())
        {
            cfg.history_point_interval_min = j["history_point_interval_min"].get<double>();
        }
        if (j.contains("max_temperature") && j["max_temperature"].is_number())
        {
            cfg.max_temperature = j["max_temperature"].get<double>();
        }

        draw_info("Successfully loaded settings from...");
    }
    catch (const nlohmann::ordered_json::exception &)
    {
        draw_error("Failed to get data from json");
        return;
    }
}

// ********** RESET MACHINE **********

// Clear the settings and results of calibration, learning and prediction
void Predict::reset_machine(Machine &mach)
{
    MachineConfig &cfg = mach.config;

    cfg.min_noise_calibration_samples = 5;
    cfg.running_threshold_multiplier = 3.0;
    cfg.min_learning_measurements = 30;
    cfg.min_learning_time_h = 1.0;
    cfg.health_index_averaging_count = 5;
    cfg.warning_health_index = 1.5;
    cfg.alarm_health_index = 2.5;
    cfg.slope_time_measurement_h = 24.0;
    cfg.history_point_interval_min = 60.0;
    cfg.max_temperature = 40.0;

    mach.baseline = BaseLineStats{};
    mach.monitoring = MonitoringResult{};
    mach.state = MachineState::IDLE;
    mach.days = PredictionResult{};
}

// ********** RE-LEARN **********

// Clear the results of learning and prediction, keep the calibration settings
void Predict::relearn_machine(Machine &mach)
{
    BaseLineStats &base = mach.baseline;

    base.healthy_rms.reset();
    base.healthy_crest.reset();
    base.healthy_kurt.reset();
    base.healthy_rms_mean = 0.0;
    base.healthy_crest_mean = 0.0;
    base.healthy_kurt_mean = 0.0;
    base.start_learning = false;
    base.learning_finished = false;

    mach.monitoring = MonitoringResult{};
    mach.days = PredictionResult{};
    mach.state = MachineState::LEARNING;
}

// ********** DRAW ERROR POPUP **********

// msg != nullptr -> report a new error
// msg == nullptr -> just draw the popup (call once per frame)
// new error replaces the older one
void Predict::draw_error(const char *msg)
{
    static std::string error_msg; // remembered between calls
    static bool pending = false;

    if (msg != nullptr)
    {
        error_msg = msg;
        pending = true;
        return;
    }

    if (pending)
    {
        ImGui::OpenPopup("Error");
        pending = false;
    }

    if (ImGui::BeginPopupModal("Error", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextColored(ImVec4_red, "%s", error_msg.c_str());
        ImGui::Spacing();

        if (ImGui::Button("OK"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

// ********** DRAW INFO POPUP **********

// msg != nullptr -> report a new info pooup
// msg == nullptr -> just draw the popup (call once per frame)
// new info popup replaces the older one
void Predict::draw_info(const char *msg)
{
    static std::string info_msg; // remembered between calls
    static bool pending = false;

    if (msg != nullptr)
    {
        info_msg = msg;
        pending = true;
        return;
    }

    if (pending)
    {
        ImGui::OpenPopup("Info");
        pending = false;
    }

    if (ImGui::BeginPopupModal("Info", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("%s", info_msg.c_str());
        ImGui::Spacing();

        if (ImGui::Button("OK"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

// ********** DRAW DAYS LEFT **********

static void draw_days_left(const char *label, double days)
{

    if (days < 0.0)
    {
        ImGui::TextColored(ImVec4_green, "%s: Stable", label);
    }
    else if (days == 0.0)
    {
        ImGui::TextColored(ImVec4_red, "%s: Reached", label);
    }
    else if (days > 365.0)
    {
        ImGui::Text("%s: > 1 year", label);
    }
    else if (days < 1.0 / 24.0) // less than 1 hour
    {
        ImGui::Text("%s: %.1f min", label, days * 24.0 * 60.0);
    }
    else if (days < 1.0) // less than 1 day
    {
        ImGui::Text("%s: %.1f h", label, days * 24.0);
    }
    else
    {
        ImGui::Text("%s: %.1f days", label, days);
    }
}

// ********** DRAW STATUS DIODE **********

static void draw_status_diode(ImU32 colour)
{
    ImVec2 min = ImGui::GetItemRectMin();
    ImVec2 max = ImGui::GetItemRectMax();
    float radius = ImGui::GetTextLineHeight() * 0.5;
    float padding = ImGui::GetStyle().ItemSpacing.x;
    ImVec2 center = ImVec2(max.x + padding + radius, (min.y + max.y) * 0.5f);
    ImGui::GetWindowDrawList()->AddCircleFilled(center, radius, colour);
}

// ********** DRAW TAB DOT **********

static void draw_tab_dot_vib(Machine &mach)
{
    // the last item is the tab
    ImVec2 min = ImGui::GetItemRectMin();
    ImVec2 max = ImGui::GetItemRectMax();
    float radius = ImGui::GetTextLineHeight() * 0.3f;
    float padding = ImGui::GetStyle().FramePadding.x;
    ImVec2 center = ImVec2(max.x - padding - radius, (min.y + max.y) * 0.5f);

    ImDrawList *draw = ImGui::GetWindowDrawList();

    switch (mach.monitoring.health_status)
    {
    case HealthStatus::NORMAL:
        draw->AddCircleFilled(center, radius, ImU32_green);
        break;
    case HealthStatus::WARNING:
        draw->AddCircleFilled(center, radius, ImU32_orange);
        break;
    case HealthStatus::ALARM:
        draw->AddCircleFilled(center, radius, ImU32_red);
        break;
    case HealthStatus::UNKNOWN:
        draw->AddCircleFilled(center, radius, ImU32_black);
        break;
    default:
        break;
    }
}

// ********** ADD MACHINE **********

// adds machine to the machines vector
void Predict::add_machine()
{
    Machine new_machine; // default settings

    // before adding new machine this for loop searches if theres is a
    // blank spot and if so it gives this blank spot number to the new machine

    // for example lets we have machines: 1, 2, 3, 5, 6
    // so another machines will be assigned number 4 instead of 7
    if ((int)machines.size() < max_number_of_machines)
    {
        int id = -1;
        for (int option = 1; option <= max_number_of_machines; option++)
        {
            bool used = false;

            for (const Machine &m : machines)
            {
                if (m.config.machine_ID == std::to_string(option))
                {
                    used = true;
                    break;
                }
            }
            if (!used)
            {
                id = option;
                break;
            }
        }

        new_machine.config.machine_ID = std::to_string(id);

        char topic[32];
        snprintf(topic, sizeof(topic), "machine/ID%d/vib", id);
        new_machine.config.vib_machine_topic = topic;

        snprintf(topic, sizeof(topic), "machine/ID%d/temp", id);
        new_machine.config.temp_machine_topic = topic;

        machines.push_back(new_machine);
    }
    else
    {
        draw_error("You reached maximum number of machines");
    }
}

// ********** REMOVE MACHINE **********

// returns false if the machine can't be removed
// returns true if it was removed successfully
bool Predict::remove_machine(int clicked_machine)
{
    if (machines.size() <= 1)
    {
        draw_error("At least one machine must stay...");
        return false;
    }

    machines.erase(machines.begin() + clicked_machine);

    // selected machine was after the removed one -> it moved one place up

    /* EXAMPLE

    Let's say we have 4 people in the queue
    1. a
    2. b -> to be removed
    3. c
    4. d -> selected

    so...

    d was at the fourth spot and after the removal of b it is at the third spot

    that's why we need to manually change the selected number

    */
    if (selected_machine > clicked_machine)
    {
        selected_machine--;
    }

    // machine was the last one -> select the last one
    if (selected_machine >= (int)machines.size())
    {
        selected_machine = (int)machines.size() - 1;
    }

    return true;
}
