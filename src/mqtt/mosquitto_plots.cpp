#include "imgui.h"
#include "implot.h"
#include "mosquitto_client.h"
#include <string>
#include <cstdlib>
#include <ctime>

// ************* DRAW PLOT ***************

// General function for plots
void MQTTClient::draw_plot(const char *topic, const char *unit, PlotData &data)
{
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

// ************* COLLECT PLOT DATA ***************

// General function for the collection of data
void MQTTClient::add_val(PlotData &data, const std::string &payload)
{
    char *end;
    double value = std::strtod(payload.c_str(), &end);
    // If 'end' didn't move or there is text after the number -> not a number
    if (end == payload.c_str() || *end != '\0')
    {
        return;
    }

    data.values.push_back(value);
    data.times.push_back((double)std::time(nullptr));

    // Keep only the last 100 values
    if (data.values.size() > 100)
    {
        data.values.erase(data.values.begin());
        data.times.erase(data.times.begin());
    }
}