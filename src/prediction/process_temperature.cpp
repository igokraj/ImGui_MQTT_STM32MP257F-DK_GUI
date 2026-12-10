#include "vibration_prediction.h"
#include "imgui.h"
#include "implot.h"
#include "imgui_stdlib.h" // InputText for std::string
#include "nlohmann/json.hpp"
#include <cstdlib>
#include <ctime>
#include "colors/colors.h"

// functions definitions
static void draw_tab_dot_temp(Machine &mach);

// ************* MACHINES TABS ***************

void Predict::draw_temp_table()
{
    ImGui::SeparatorText("Machines");

    // ---------- LEFT: list of machines ----------

    ImGui::BeginChild("temp_machine_list", ImVec2(300, 0),
                      ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);

    for (int i = 0; i < (int)machines.size(); i++)
    {
        char label[32];
        snprintf(label, sizeof(label), "Machine ID%s    ", machines[i].config.machine_ID.c_str()); // spaces = room for the dot

        if (ImGui::Selectable(label, selected_machine == i))
        {
            selected_machine = i;
        }

        // dot at the right edge of the row, for every machine
        draw_tab_dot_temp(machines[i]);
        ImGui::SetItemTooltip(
            "Black dot -> no info\nGreen dot -> NORMAL\nRed dot -> HIGH TEMPERATURE"
        );
    }

    ImGui::EndChild();

    ImGui::SameLine();

    // ---------- RIGHT: temperature plot of the selected machine ----------

    ImGui::BeginChild("temp_machine_details", ImVec2(0, 0), ImGuiChildFlags_Borders);

    // allow user to specify the max. temp. for each machine
    ImGui::SeparatorText("ALARM Temperature");
    ImGui::InputDouble("Temperature", &machines[selected_machine].config.max_temperature, 0.0, 0.0, "%.1f");
    ImGui::SetItemTooltip("What is the alarming temperature for this machine?");

    ImGui::SeparatorText("Temperature plot");
    draw_temp_plot(machines[selected_machine], "C");


    ImGui::EndChild();
}

// ************* COLLECT PLOT DATA ***************

// General function for the collection of data
void Predict::add_temperature(Machine &mach, const std::string &payload)
{
    char *end;
    double temp_value = std::strtod(payload.c_str(), &end);
    // If 'end' didn't move or there is text after the number -> not a number
    if (end == payload.c_str() || *end != '\0')
    {
        return;
    }

    mach.temp_data.values.push_back(temp_value);
    mach.temp_data.times.push_back((double)std::time(nullptr));

    // Keep only the last 100 values
    if (mach.temp_data.values.size() > 100)
    {
        mach.temp_data.values.erase(mach.temp_data.values.begin());
        mach.temp_data.times.erase(mach.temp_data.times.begin());
    }
}

// ************* DRAW PLOT ***************

// General function for plots
void Predict::draw_temp_plot(Machine &mach, const char *unit)
{
    TempData &data = mach.temp_data;
    const char *topic = mach.config.temp_machine_topic.c_str();

    if (data.values.empty())
    {
        ImGui::Text("Waiting for data on %s...", topic);
        return;
    }

    ImGui::Text("Current: %.2f %s", data.values.back(), unit);

    if (ImPlot::BeginPlot(topic, ImVec2(-1, -1), ImPlotFlags_NoLegend))
    {
        ImPlot::SetupAxes("Time", unit, ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
        ImPlot::SetupAxisScale(ImAxis_X1, ImPlotScale_Time);
        ImPlot::PlotLine(topic, data.times.data(), data.values.data(), (int)data.values.size());
        ImPlot::EndPlot();
    }
}

// *********** DRAW TAB DOT ************

static void draw_tab_dot_temp(Machine &mach)
{
    // the last item is the tab
    ImVec2 min = ImGui::GetItemRectMin();
    ImVec2 max = ImGui::GetItemRectMax();
    float radius = ImGui::GetTextLineHeight() * 0.3f;
    float padding = ImGui::GetStyle().FramePadding.x;
    ImVec2 center = ImVec2(max.x - padding - radius, (min.y + max.y) * 0.5f);

    ImDrawList *draw = ImGui::GetWindowDrawList();

    // draw black dot if there is no data
    if (mach.temp_data.values.empty())
    {
        draw->AddCircleFilled(center, radius, ImU32_black);
        return;
    }

    // draw red dot if the temperature is high, green if it is normal
    double last_temp = mach.temp_data.values.back();

    if (last_temp > mach.config.max_temperature)
    {
        draw->AddCircleFilled(center, radius, ImU32_red);
    }
    else
    {
        draw->AddCircleFilled(center, radius, ImU32_green);
    }
}
