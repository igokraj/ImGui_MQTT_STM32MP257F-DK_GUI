#include "vibration_prediction.h"
#include "imgui.h"
#include "implot.h"
#include "colors/colors.h"
#include "imgui_stdlib.h" // InputText for std::string
#include <vector>

// ************* MONITORING ***************

void Predict::monitor(Machine &mach)
{

    MonitoringResult &res = mach.monitoring;
    BaseLineStats &base = mach.baseline;
    MachineConfig &cfg = mach.config;

    double rms = mach.esp32_sample.rms_total();

    res.is_machine_running = rms > base.running_rms_threshold;

    if (res.is_machine_running)
    {
        // calculate how much the current rms exceeds the healthy_rms
        // and put it in a queue for averaging
        res.health_index = rms / base.healthy_rms_mean;
        res.recent_health_index_values.push_back(res.health_index);

        // average the last "health_index_averaging_count" values
        if ((int)res.recent_health_index_values.size() > cfg.health_index_averaging_count)
        {
            res.recent_health_index_values.pop_front();
        }

        double sum = 0.0;

        for (double value : res.recent_health_index_values)
        {
            sum += value;
        }
        res.health_index_averaged = sum / res.recent_health_index_values.size();

        // return state of the machine based on the value above
        res.health_status = give_machine_state(res.health_index_averaged, cfg);

        double now = get_time_s();
        // min -> s
        double point_interval_s = cfg.history_point_interval_min * 60.0;
        // h -> s
        double slope_interval_s = cfg.slope_time_measurement_h * 3600.0;

        // required points to start prediction
        int points_in_window = (int)(cfg.slope_time_measurement_h * 60 / cfg.history_point_interval_min);

        // put the average health index in the history queue once
        // in a set period (cfg.history_point_interval_min)
        if (res.health_index_history.empty() ||
            now - res.health_index_history.back().time_s >= point_interval_s)
        {
            HealthIndexPoint point;
            point.time_s = now;
            point.health_index = res.health_index_averaged;
            res.health_index_history.push_back(point);

            // keep only the points from the slope window (at least 2 for the line)
            while ((int)res.health_index_history.size() > points_in_window &&
                   res.health_index_history.size() > 2)
            {
                res.health_index_history.pop_front();
            }

            if ((int)res.health_index_history.size() >= points_in_window)
            {
                res.start_prediction = true;
            }
        }
    }
}

// ************* MACHINE HEALTH STATUS ***************

// return machine state based on average health_index in the monitor(...) function
HealthStatus Predict::give_machine_state(double average, MachineConfig &cfg)
{
    if (average >= cfg.alarm_health_index)
    {
        return HealthStatus::ALARM;
    }
    else if (average >= cfg.warning_health_index)
    {
        return HealthStatus::WARNING;
    }
    else
    {
        return HealthStatus::NORMAL;
    }
}

// ************* LINEAR REGRESSION ***************

double Predict::linear_regression(const std::deque<HealthIndexPoint> &history)
{
    int n = (int)history.size();

    // at least 2 points are needed for a line
    if (n < 2)
    {
        return 0.0;
    }

    // linear regression formula
    // a = (n·Σxy − Σx·Σy) / (n·Σx² − (Σx)²)
    // y -> health_index
    // x -> time_s

    double sum_x = 0.0, sum_y = 0.0, sum_xy = 0.0, sum_x2 = 0.0;

    double t0 = history.front().time_s;

    for (const HealthIndexPoint &p : history)
    {
        double x = (p.time_s - t0) / 3600.0;
        double y = p.health_index;

        sum_x += x;
        sum_y += y;
        sum_xy += x * y;
        sum_x2 += x * x;
    }

    // a -> function slope
    double a = (n * sum_xy - sum_x * sum_y) / (n * sum_x2 - sum_x * sum_x);

    return a;
}

// ************* PREDICT DAYS LEFT ***************

// return days left either for warning or alarm status based on the linear
// regression function slope
PredictionResult Predict::predict_days_left(double a, Machine &mach)
{
    MachineConfig &cfg = mach.config;
    MonitoringResult &res = mach.monitoring;

    // time = (threshold - current) / a
    // a -> health_index growth per hour

    PredictionResult days;

    double current = res.health_index_averaged;

    // threshold already exceeded
    if (current >= cfg.warning_health_index)
        days.days_left_warning = 0.0;
    if (current >= cfg.alarm_health_index)
        days.days_left_alarm = 0.0;

    // health_index is not growing -> no threshold will be reached
    if (a <= 0.0)
    {
        return days;
    }

    if (current < cfg.warning_health_index)
        days.days_left_warning = ((cfg.warning_health_index - current) / a) / 24.0;
    if (current < cfg.alarm_health_index)
        days.days_left_alarm = ((cfg.alarm_health_index - current) / a) / 24.0;

    return days;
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
                std::chrono::system_clock::now().time_since_epoch()).count();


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
                std::chrono::system_clock::now().time_since_epoch()).count();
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
