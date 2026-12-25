#include "vibration_prediction.h"
#include "imgui.h"
#include "implot.h"
#include "colors/colors.h"
#include <chrono>
#include <vector>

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

    if (ImPlot::BeginPlot("Prediction", ImVec2(-1, 500)))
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
