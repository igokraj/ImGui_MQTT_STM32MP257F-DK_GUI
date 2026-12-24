#include "vibration_prediction.h"
#include "imgui.h"
#include "implot.h"
#include "imgui_stdlib.h" // InputText for std::string
#include "nlohmann/json.hpp"
#include <cstdlib>
#include <ctime>
#include "colors/colors.h"

// function declarations
static void draw_tab_dot_current(Machine &mach);

// ************* CURRENT WINDOW ***************

void Predict::draw_current_table()
{
    ImGui::SeparatorText("Machines");

    // ---------- LEFT: list of machines ----------

    ImGui::BeginChild("current_machine_list", ImVec2(300, 0),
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
        draw_tab_dot_current(machines[i]);
        ImGui::SetItemTooltip(
            "Black dot -> no info\nGreen dot -> NORMAL\nRed dot -> HIGH CURRENT");
    }

    ImGui::EndChild();

    ImGui::SameLine();

    // ---------- RIGHT: current plot of the selected machine ----------

    ImGui::BeginChild("current_machine_details", ImVec2(0, 0), ImGuiChildFlags_Borders);

    // allow user to specify the max. current for each machine
    ImGui::SeparatorText("ALARM Current");
    ImGui::InputDouble("Current [A]", &machines[selected_machine].config.max_current, 0.0, 0.0, "%.1f");
    ImGui::SetItemTooltip("What is the alarming current for this machine?");

    ImGui::SeparatorText("Current plot");
    draw_current_plot(machines[selected_machine], "A");

    ImGui::EndChild();
}

// ************* COLLECT PLOT DATA ***************

// General function for the collection of data
void Predict::add_current(Machine &mach)
{
    double current_value = mach.esp32_sample.current;

    mach.curr_data.values.push_back(current_value);
    mach.curr_data.times.push_back((double)std::time(nullptr));

    // Keep only the last 100 values
    if (mach.curr_data.values.size() > 100)
    {
        mach.curr_data.values.erase(mach.curr_data.values.begin());
        mach.curr_data.times.erase(mach.curr_data.times.begin());
    }
}

// ************* DRAW PLOT ***************

// General function for plots
void Predict::draw_current_plot(Machine &mach, const char *unit)
{
    CurrentData &data = mach.curr_data;
    const char *topic = mach.config.machine_topic.c_str();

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

static void draw_tab_dot_current(Machine &mach)
{
    // the last item is the tab
    ImVec2 min = ImGui::GetItemRectMin();
    ImVec2 max = ImGui::GetItemRectMax();
    float radius = ImGui::GetTextLineHeight() * 0.3f;
    float padding = ImGui::GetStyle().FramePadding.x;
    ImVec2 center = ImVec2(max.x - padding - radius, (min.y + max.y) * 0.5f);

    ImDrawList *draw = ImGui::GetWindowDrawList();

    // draw black dot if there is no data
    if (mach.curr_data.values.empty())
    {
        draw->AddCircleFilled(center, radius, ImU32_black);
        return;
    }

    // draw red dot if the current is high, green if it is normal
    double last_current = mach.curr_data.values.back();

    if (last_current > mach.config.max_current)
    {
        draw->AddCircleFilled(center, radius, ImU32_red);
    }
    else
    {
        draw->AddCircleFilled(center, radius, ImU32_green);
    }
}
