#include "vibration_prediction.h"
#include "imgui.h"
#include "implot.h"
#include "colors/colors.h"
#include "nlohmann/json.hpp"
#include <fstream>
#include <string>

// functions definitions
static void draw_days_left(const char *label, double days);
static void draw_status_diode(ImU32 colour);
static void draw_tab_dot_vib(Machine &mach);

// ********** VIBRATION WINDOW **********

void Predict::draw_config_table()
{
    // error and info popup - must be drawn every frame
    draw_error();
    draw_info();

    // ---------- LEFT: list of machines ----------

    draw_machine_list();

    ImGui::SameLine();

    // ---------- RIGHT: details of the selected machine ----------

    // reference to the selected machine
    Machine &mach = machines[selected_machine];

    draw_machine_details(mach);

    draw_additional_options(mach);
}

// ----------------- FUNCTIONS -----------------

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

// ********** ADDITIONAL OPTIONS **********

void Predict::draw_additional_options(Machine &mach)
{
    // ********** RESTART THE LEARNING PROCESS **********

    ImGui::Spacing();
    ImGui::SeparatorText("Relearn system");

    const char *popup_relearn = "Confirm relearn";

    if (ImGui::Button("Relearn"))
    {
        if (mach.state != MachineState::PREDICTING)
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

        ImGui::Text("Relearn machine ID%s?", mach.config.machine_ID.c_str());
        ImGui::Text("All learning data will be lost...");
        ImGui::Spacing();

        if (ImGui::Button("Yes"))
        {
            relearn_machine(mach);
            draw_info(("Machine ID" + mach.config.machine_ID +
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

        ImGui::Text("Reset machine ID%s?", mach.config.machine_ID.c_str());
        ImGui::Text("All calibration, learning and prediction data will be lost...");
        ImGui::Spacing();

        if (ImGui::Button("Yes"))
        {
            reset_machine(mach);
            draw_info(("Machine ID" + mach.config.machine_ID + " has been reset.").c_str());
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
        snprintf(profile_name, sizeof(profile_name), "ID%s", mach.config.machine_ID.c_str());
        save_settings(mach, profile_name);
    }
    ImGui::SetItemTooltip("Save settings of the machine ID%s into json file", mach.config.machine_ID.c_str());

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
            // unique ID for every X button
            if (ImGui::Button(("X##profile" + std::to_string(p)).c_str()))
            {
                delete_settings(saved_profiles[p], p);
                break; // the list has changed -> stop drawing it in this frame
            }
            ImGui::SetItemTooltip("Removes the profile %s", saved_profiles[p].c_str());

            ImGui::SameLine();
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
            get_settings(mach, saved_profiles[selected_profile]);
        }
    }
    ImGui::SetItemTooltip("Loads the settings from the list into the currently chosen machine");

    ImGui::EndChild();
}

// ********** MACHINE LIST **********

void Predict::draw_machine_list()
{
    ImGui::SeparatorText("Machines");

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
        ImGui::Text("All data will be lost...");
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
}

// ********** MACHINE DETAILS **********

void Predict::draw_machine_details(Machine &mach)
{
    ImGui::BeginChild("machine_details", ImVec2(0, 0), ImGuiChildFlags_Borders);

    switch (mach.state)
    {
    case MachineState::IDLE:
    {
        if (ImGui::Button("CALIBRATE"))
        {
            start_calibration(mach);
        }
        ImGui::SetItemTooltip("Machine must be STOPPED. Measures the background noise");
        break;
    }

    case MachineState::CALIBRATION:

    {
        int samples = mach.baseline.standstill_rms.sample_count();
        int total = mach.config.min_noise_calibration_samples;

        ImGui::Text("Keep the machine stopped, calibrating...");
        ImGui::ProgressBar((float)samples / total);
        ImGui::Text("Samples: %d / %d", samples, total);
        break;
    }

    case MachineState::LEARNING:
    {
        if (mach.baseline.calibrating_finished)
        {
            if (!mach.baseline.start_learning)
            {
                ImGui::Text("Machine is calibrated");
                ImGui::Text("Start the machine and press \"LEARNING\" button to start learning");
                if (ImGui::Button("LEARNING"))
                {
                    start_learning(mach);
                }
                ImGui::SetItemTooltip("Machine must be RUNNING. Learns its normal vibration");
            }
            else
            {
                // SAMPLES BAR

                int samples = mach.baseline.healthy_rms.sample_count();
                int total = mach.config.min_learning_measurements;

                // TIME BAR

                // get the learning phase start time
                double start_time = mach.baseline.phase_start_time_s;
                // h -> s (how much time must pass)
                double learning_time_s = mach.config.min_learning_time_h * 3600.0;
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
        MonitoringResult &res = mach.monitoring;
        PredictionResult &d = mach.days;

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
                              mach.baseline.running_rms_threshold,
                              mach.config.running_threshold_multiplier);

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
                              mach.config.warning_health_index,
                              mach.config.alarm_health_index);

        if (!res.start_prediction)
        {
            ImGui::Text("Collecting history: %d points", (int)res.health_index_history.size());
        }

        draw_days_left("Warning threshold", d.days_left_warning);
        ImGui::SetItemTooltip("Estimate from the linear trend, not a guarantee");
        draw_days_left("Alarm threshold", d.days_left_alarm);
        ImGui::SetItemTooltip("Estimate from the linear trend, not a guarantee");

        draw_prediction_plot(mach);
        break;
    }

    default:
        break;
    }

    // Content of the tab for mach
    if (mach.state != MachineState::PREDICTING ||
        ImGui::CollapsingHeader("Settings"))
    {
        give_machine_data(mach);
    }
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

// ************* PREDICTION PLOT ***************

void Predict::draw_prediction_plot(Machine &mach)
{
    MachineConfig &cfg = mach.config;
    MonitoringResult &res = mach.monitoring;

    // fit both axes once when the first data appears (default view is the year 1970)
    if (!res.plot_fitted && res.health_index_history.size() >= 2)
    {
        ImPlot::SetNextAxesToFit();
        res.plot_fitted = true;
    }

    if (ImPlot::BeginPlot("Prediction"))
    {

        // draw threshold lines (alarm and warning)
        ImPlot::SetupAxes("Time", "Health index");

        // used to avoid displaying the year 1970 on the X time axis
        if (res.health_index_history.size() < 2)
        {
            double real_now_s = std::chrono::duration<double>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count();

            // no history yet so show the last 5 minutes up to now
            ImPlot::SetupAxisLimits(ImAxis_X1, real_now_s - 300.0, real_now_s, ImPlotCond_Always);
        }

        // added constraint here, so that the health_index values
        // on the Y axis do not grow when the plot is zoomed out
        double max_y = mach.config.alarm_health_index * 4;
        ImPlot::SetupAxisLimitsConstraints(ImAxis_Y1, 0.0, max_y);

        // X axis shows real clock time
        ImPlot::SetupAxisScale(ImAxis_X1, ImPlotScale_Time);
        ImPlot::GetStyle().UseLocalTime = true;
        ImPlot::GetStyle().Use24HourClock = true;

        ImPlotSpec threshold_spec;
        threshold_spec.Flags = ImPlotInfLinesFlags_Horizontal;

        threshold_spec.LineColor = ImVec4_orange;
        ImPlot::PlotInfLines("WARNING", &cfg.warning_health_index, 1, threshold_spec);

        threshold_spec.LineColor = ImVec4_red;
        ImPlot::PlotInfLines("ALARM", &cfg.alarm_health_index, 1, threshold_spec);

        if (res.health_index_history.size() >= 2)
        {
            // offset = real time now - steady time now
            // steady time + offset -> real time (unix seconds)
            // real time with fractions of a second
            double real_now_s = std::chrono::duration<double>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count();
            double offset = real_now_s - get_time_s();

            // first point of the history in real time
            double t0 = res.health_index_history.front().time_s + offset;

            std::vector<double> xs, ys;

            for (const HealthIndexPoint &p : res.health_index_history)
            {
                xs.push_back(p.time_s + offset); // real time for the time axis
                ys.push_back(p.health_index);
            }

            ImPlot::PlotScatter("History", xs.data(), ys.data(), (int)xs.size());

            if (res.start_prediction)
            {
                // a -> health index growth per hour, so the line is calculated
                // in hours from the first point, like in linear_regression
                double a = res.health_index_growth;

                double mean_x = 0.0, mean_y = 0.0;

                for (size_t k = 0; k < xs.size(); k++)
                {
                    mean_x += (xs[k] - t0) / 3600.0; // real time -> hours from the first point
                    mean_y += ys[k];
                }

                mean_x /= xs.size();
                mean_y /= ys.size();

                // y = ax + b
                double b = mean_y - a * mean_x;

                // end of the line at the alarm threshold
                double x_end = (xs.back() - t0) / 3600.0;
                if (a > 0.0)
                {
                    x_end = (cfg.alarm_health_index - b) / a;
                }

                // hours -> real time for the time axis
                double line_x[2] = {t0, t0 + x_end * 3600.0};

                // y = a * 0 + b = b -> beginning
                double line_y[2] = {b, a * x_end + b};

                // draw trend line
                ImPlotSpec trend_spec;

                trend_spec.LineColor = ImVec4_green;
                ImPlot::PlotLine("Trend", line_x, line_y, 2, trend_spec);
            }
        }

        ImPlot::EndPlot();
    }
}
